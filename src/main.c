/*
 * Blite - a supercharged, portable BRIEF-style console editor in a single file.
 * This is the C99 version of the C# program of the same name.
 */
#include <stdio.h>
#include <stdlib.h>

#include "application/command_line.h"
#include "configuration/config_file.h"
#include "configuration/user_folder.h"
#include "core/editor.h"
#include "foundation/string_list.h"
#include "help/manual.h"
#include "highlighting/syntax_library.h"
#include "platform/arguments.h"
#include "platform/file_system.h"
#include "platform/system_errors.h"
#include "sessions/recovery_store.h"
#include "terminals/terminal.h"

#ifdef _WIN32
#include <windows.h>
#endif

/* What --version prints. */
static const char *const version_text =
    "Blite " EDITOR_VERSION "\n"
    "Copyright (C) 2026-2027 Mikael Egevig.  License GPLv3+: GNU GPL version 3 or later.\n"
    "This is free software, with no warranty.  Syntax files by others: see LICENSE-SYNTAXES.md.\n"
    "Home page: " EDITOR_HOME_PAGE;

static void print_line(FILE *stream, const char *text)
{
#ifdef _WIN32
    /* The console shows UTF-8 correctly only with the UTF-8 code page. Without a console (0), there is none to set. */
    UINT previous = GetConsoleOutputCP();
    if (previous == 0)
    {
        fprintf(stream, "%s\n", text);
        return;
    }
    if (!SetConsoleOutputCP(65001))
        SYSTEM_ERROR_WINDOWS("SetConsoleOutputCP", "UTF-8 output");
    fprintf(stream, "%s\n", text);
    fflush(stream); /* before the code page is set back; a failure stays in ferror, which main checks at the end */
    if (!SetConsoleOutputCP(previous))
        SYSTEM_ERROR_WINDOWS("SetConsoleOutputCP", "restoring the console's code page");
#else
    fprintf(stream, "%s\n", text);
#endif
}

/* The user's global blite.cfg, or NULL if there is none. */
static ConfigFile *read_global_file(void)
{
    char *folder = user_folder_path();
    if (folder == NULL)
        return NULL;
    char *path = fs_join(folder, CONFIG_FILE_GLOBAL_NAME);
    ConfigFile *global = config_file_read(path);
    free(path);
    free(folder);
    return global;
}

/*
 * The failed system calls no popup could show (such as restoring the terminal at the end), on stderr once the terminal is back to
 * normal, so that they stay visible.
 */
static void print_system_errors(void)
{
    char *failure;
    while ((failure = system_errors_take()) != NULL)
    {
        fprintf(stderr, "blite: %s Please report it at " EDITOR_ISSUES_PAGE "\n", failure);
        free(failure);
    }
}

/*
 * The exit status, after the failed calls no popup showed are written and the output is checked: a write that failed (a full
 * disk, a closed pipe) is in the stream's error flag, so that one check covers every printf. A failed write gives 2, as other
 * failures do. When stderr itself fails, nothing can say so: then the exit status alone.
 */
static int finish_output(int result)
{
    print_system_errors();
    if (fflush(stdout) != 0 || ferror(stdout))
    {
        fprintf(stderr, "blite: the output could not be written\n");
        result = 2;
    }
    if (fflush(stderr) != 0 || ferror(stderr))
        result = 2;
    return result;
}

static int edit(CommandLine *command_line, const ConfigFile *project)
{
    const char *error = NULL;
    Terminal *terminal = terminal_open(&error);
    if (terminal == NULL)
    {
        fprintf(stderr, "blite: %s\n", error);
        return 1;
    }
    Editor *editor = editor_new(terminal, &command_line->settings);
    editor_start(editor, command_line, project);
    editor_run(editor);
    recovery_store_forget_all(editor->recovery); /* The user chose to exit: changes not saved were not wanted. */
    char *session_error = NULL;
    int session_result = editor_save_session(editor, &session_error);
    terminal_close(terminal);
    editor_free(editor);
    terminal_destroy(terminal);
    if (session_result != 0)
    {
        /* Reported once the terminal is back to normal, so the message stays visible. */
        fprintf(stderr, "blite: the session was not saved: %s\n", session_error);
        free(session_error);
    }
    return 0;
}

/* --check-manual: prints what is wrong with the built-in manual; returns 1 if anything is, else 0. */
static int check_manual(void)
{
    Manual *manual = manual_new();
    StringList problems;
    strlist_init(&problems);
    manual_check(manual, &problems);
    StringList keys;
    strlist_init(&keys);
    editor_key_names(&keys);
    manual_check_keys(manual, &keys, &problems);
    for (int i = 0; i < problems.length; i++)
        print_line(stdout, problems.data[i]);
    printf("%d problem%s\n", problems.length, problems.length == 1 ? "" : "s");
    int result = problems.length == 0 ? 0 : 1;
    strlist_free(&keys);
    strlist_free(&problems);
    manual_free(manual);
    return result;
}

int main(int argc, char **argv)
{
    StringList arguments;
    strlist_init(&arguments);
    platform_arguments(argc, argv, &arguments);
    ConfigFile *global = read_global_file();
    char *folder = fs_current_directory();
    ConfigFile *project = config_file_find_project(folder);
    CommandLine command_line;
    command_line_parse(&command_line, &arguments, global, project);
    if (command_line.action == START_EDIT && command_line.new_session)
    {
        if (config_file_create_project(folder) != 0)
        {
            fprintf(stderr, "blite: cannot create " CONFIG_FILE_PROJECT_NAME " in %s: %s\n", folder, fs_last_error());
            command_line.action = START_FAILED;
        }
        else
        {
            /* The new project replaces one in a folder above, and so do its settings. */
            config_file_free(project);
            project = config_file_find_project(folder);
            command_line_free(&command_line);
            command_line_parse(&command_line, &arguments, global, project);
        }
    }
    free(folder);
    strlist_free(&arguments);
    int result = 0;
    switch (command_line.action)
    {
        case START_SHOW_HELP:
            print_line(stdout, command_line_usage);
            break;
        case START_SHOW_VERSION:
            print_line(stdout, version_text);
            break;
        case START_CHECK_SYNTAX:
        {
            for (int i = 0; i < command_line.messages.length; i++)
                fprintf(stderr, "blite: %s\n", command_line.messages.data[i]);
            SyntaxLibrary *library = syntax_library_load(command_line.settings.syntax_folder);
            result = syntax_library_check(library, stdout);
            syntax_library_free(library);
            break;
        }
        case START_CHECK_MANUAL:
            result = check_manual();
            break;
        case START_REPORT_ERROR:
            fprintf(stderr, "blite: %s\n", command_line.error_message);
            result = 2;
            break;
        case START_FAILED:
            result = 2;
            break;
        default:
            result = edit(&command_line, project);
            break;
    }
    command_line_free(&command_line);
    config_file_free(project);
    config_file_free(global);
    return finish_output(result);
}
