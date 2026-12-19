#include "command_line.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"
#include "rendering/themes.h"

const char *const command_line_usage =
    "Blite \xE2\x80\x94 BRIEF Lite, a BRIEF-style console editor\n"
    "\n"
    "usage: blite [options] [+line] [file ...]\n"
    "\n"
    "Files may be wildcard patterns such as *.cs or src/**/*.cs.\n"
    "In a project, its last session is restored first (see .blite.cfg).\n"
    "\n"
    "  +N          go to line N of the first file\n"
    "  -t          insert spaces instead of tab characters (as in BRIEF)\n"
    "  -b          toggle automatic backup (.bak) files (default on)\n"
    "  -s          toggle removing trailing whitespace when saving (default off;\n"
    "              Markdown, diff and patch files keep theirs)\n"
    "  -T N        tab width (default 8: stops at 9, 17, 25 ...)\n"
    "  -r N        show a vertical ruler at column N (0: none)\n"
    "  -n          no autoindent\n"
    "  -y          toggle syntax coloring (default on)\n"
    "  --theme NAME  color theme: brief (white on blue, the default),\n"
    "              dark (nano's colors), light, or mono (the terminal's own)\n"
    "  --colors N  16 or 256 colors (default: from TERM; 256 on Windows)\n"
    "  --mono      same as --theme mono\n"
    "  --readonly  open the files named here read-only\n"
    "  --no-session  don't restore or save the project's session\n"
    "  --check-syntax  report syntax-file patterns that cannot be used\n"
    "  -h          this help\n"
    "  -v          version\n"
    "\n"
    "Options can also be given in the BLITE_FLAGS environment variable, and\n"
    "settings in ~/.config/blite/blite.cfg and the project file .blite.cfg,\n"
    "each overriding the one before; the command line wins over all of them.\n"
    "Press Alt+H inside the editor for the key summary.";

static int parse_int(const char *text, int *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX)
    {
        return 0;
    }
    *value = (int)parsed;
    return 1;
}

static void set_tab_width(CommandLine *command_line, const char *text)
{
    int width;
    if (parse_int(text, &width) && width > 0 && width <= EDITOR_SETTINGS_MAX_TAB_WIDTH)
    {
        command_line->settings.tab_width = width;
    }
}

static void report_error(CommandLine *command_line, const char *message)
{
    command_line->action = START_REPORT_ERROR;
    snprintf(command_line->error_message, sizeof(command_line->error_message), "%s", message);
}

/* Handles the column of "-r N"; returns 0 (with an error) for a bad value. */
static int set_ruler_column(CommandLine *command_line, const char *text)
{
    int column;
    if (!parse_int(text, &column) || column < 0 || column > EDITOR_SETTINGS_MAX_RULER_COLUMN)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "-r needs a column number from 1 to %d (0: no ruler)", EDITOR_SETTINGS_MAX_RULER_COLUMN);
        report_error(command_line, sb_text(&message));
        sb_free(&message);
        return 0;
    }
    command_line->settings.ruler_column = column;
    return 1;
}

/* Handles "--theme NAME" and "--colors N"; returns 0 (with an error) for a bad value. */
static int set_value(CommandLine *command_line, const char *option, const char *value)
{
    if (strcmp(option, "--theme") == 0)
    {
        const Theme *theme = themes_find(value);
        if (theme == NULL)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "unknown theme %s (known: ", value);
            themes_names(&message);
            sb_append_char(&message, ')');
            report_error(command_line, sb_text(&message));
            sb_free(&message);
            return 0;
        }
        snprintf(command_line->settings.theme_name, sizeof(command_line->settings.theme_name), "%s", theme->name);
        return 1;
    }
    ColorDepth depth;
    if (!color_depth_parse(value, &depth))
    {
        report_error(command_line, "--colors must be 16 or 256");
        return 0;
    }
    command_line->settings.has_color_depth = 1;
    command_line->settings.color_depth = depth;
    return 1;
}

/* Returns 0 when parsing stops (an action other than editing, or an error). */
static int parse_option(CommandLine *command_line, const char *argument)
{
    EditorSettings *settings = &command_line->settings;
    if (strcmp(argument, "-h") == 0 || strcmp(argument, "--help") == 0 || strcmp(argument, "-?") == 0)
    {
        command_line->action = START_SHOW_HELP;
        return 0;
    }
    if (strcmp(argument, "-v") == 0 || strcmp(argument, "--version") == 0)
    {
        command_line->action = START_SHOW_VERSION;
        return 0;
    }
    if (strcmp(argument, "--check-syntax") == 0)
    {
        command_line->action = START_CHECK_SYNTAX;
        return 0;
    }
    if (strcmp(argument, "-t") == 0)
    {
        settings->use_tabs = 0;
        return 1;
    }
    if (strcmp(argument, "-n") == 0)
    {
        settings->auto_indent = 0;
        return 1;
    }
    if (strcmp(argument, "-b") == 0)
    {
        settings->create_backups = !settings->create_backups;
        return 1;
    }
    if (strcmp(argument, "-s") == 0)
    {
        settings->strip_trailing = !settings->strip_trailing;
        return 1;
    }
    if (strcmp(argument, "-y") == 0)
    {
        settings->syntax_coloring = !settings->syntax_coloring;
        return 1;
    }
    if (strcmp(argument, "--mono") == 0 || strcmp(argument, "-mono") == 0)
    {
        snprintf(settings->theme_name, sizeof(settings->theme_name), "%s", theme_mono.name);
        return 1;
    }
    if (strcmp(argument, "--readonly") == 0)
    {
        command_line->read_only = 1;
        return 1;
    }
    if (strcmp(argument, "--no-session") == 0)
    {
        settings->use_session = 0;
        return 1;
    }
    if (strncmp(argument, "-T", 2) == 0 && strlen(argument) > 2)
    {
        set_tab_width(command_line, argument + 2);
        return 1;
    }
    if (strncmp(argument, "-r", 2) == 0 && strlen(argument) > 2)
    {
        return set_ruler_column(command_line, argument + 2);
    }
    int line;
    if (argument[0] == '+' && argument[1] != '\0' && parse_int(argument + 1, &line))
    {
        command_line->start_line = line;
        return 1;
    }
    if (argument[0] == '-' && argument[1] != '\0')
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "unknown option %s", argument);
        report_error(command_line, sb_text(&message));
        sb_free(&message);
        return 0;
    }
    strlist_add(&command_line->files, argument);
    return 1;
}

/* Parses a list of arguments; returns 0 if parsing stopped (an action other than editing, or an error). */
static int parse_arguments(CommandLine *command_line, const StringList *arguments)
{
    for (int i = 0; i < arguments->length; i++)
    {
        const char *argument = arguments->data[i];
        if (strcmp(argument, "--") == 0)
        {
            for (int j = i + 1; j < arguments->length; j++)
            {
                strlist_add(&command_line->files, arguments->data[j]);
            }
            return 1;
        }
        if (strcmp(argument, "-T") == 0 && i + 1 < arguments->length)
        {
            i++;
            set_tab_width(command_line, arguments->data[i]);
            continue;
        }
        if (strcmp(argument, "-r") == 0 && i + 1 < arguments->length)
        {
            i++;
            if (!set_ruler_column(command_line, arguments->data[i]))
            {
                return 0;
            }
            continue;
        }
        if ((strcmp(argument, "--theme") == 0 || strcmp(argument, "--colors") == 0) && i + 1 < arguments->length)
        {
            i++;
            if (!set_value(command_line, argument, arguments->data[i]))
            {
                return 0;
            }
            continue;
        }
        if (strncmp(argument, "--theme=", 8) == 0 || strncmp(argument, "--colors=", 9) == 0)
        {
            const char *equals = strchr(argument, '=');
            char option[16];
            snprintf(option, sizeof(option), "%.*s", (int)(equals - argument), argument);
            if (!set_value(command_line, option, equals + 1))
            {
                return 0;
            }
            continue;
        }
        if (!parse_option(command_line, argument))
        {
            return 0;
        }
    }
    return 1;
}

/* Splits BLITE_FLAGS at spaces. */
static void read_flags(StringList *flags)
{
    const char *text = getenv(COMMAND_LINE_FLAGS_VARIABLE);
    if (text == NULL)
    {
        return;
    }
    const char *p = text;
    while (*p != '\0')
    {
        while (*p == ' ')
        {
            p++;
        }
        const char *end = p;
        while (*end != '\0' && *end != ' ')
        {
            end++;
        }
        if (end > p)
        {
            strlist_add_owned(flags, mem_strndup(p, (size_t)(end - p)));
        }
        p = end;
    }
}

/*
 * Reads a [startup] section: "open = PATH" lines naming files to open at every start. A path must start with "~" or be
 * absolute, since a relative one would depend on the folder Blite starts in.
 */
static void read_startup(CommandLine *command_line, const KeyValueSection *section, StringList *problems)
{
    for (int i = 0; i < section->keys.length; i++)
    {
        const char *key = section->keys.data[i];
        const char *path = section->values.data[i];
        StringBuilder problem;
        sb_init(&problem);
        if (strcmp(key, "open") != 0)
        {
            sb_append_format(&problem, "unknown [startup] key %s", key);
        }
        else if (path[0] != '~' && !fs_is_rooted(path))
        {
            sb_append_format(&problem, "[startup] file %s must start with ~ or be a full path", path);
        }
        else
        {
            strlist_add(&command_line->startup, path);
        }
        if (problem.length > 0)
        {
            strlist_add_owned(problems, sb_take(&problem));
        }
        else
        {
            sb_free(&problem);
        }
    }
}

/*
 * Applies a configuration file's [settings] sections, in order, and the global file's [startup] (`is_global`), and notes what
 * is wrong with the file in one message, such as ".blite.cfg: 1 line could not be read; unknown setting tab-size." (`name` is
 * how the message names the file).
 */
static void apply_config_file(CommandLine *command_line, const ConfigFile *file, const char *name, int is_global)
{
    if (config_file_problem(file) != NULL)
    {
        strlist_add(&command_line->messages, config_file_problem(file));
        return;
    }
    StringList problems;
    strlist_init(&problems);
    const KeyValueFile *contents = config_file_contents(file);
    int skipped = key_value_file_skipped_lines(contents);
    if (skipped > 0)
    {
        StringBuilder problem;
        sb_init(&problem);
        sb_append_format(&problem, "%d line%s could not be read", skipped, skipped == 1 ? "" : "s");
        strlist_add_owned(&problems, sb_take(&problem));
    }
    for (int i = 0; i < key_value_file_section_count(contents); i++)
    {
        const KeyValueSection *section = key_value_file_section(contents, i);
        if (strcmp(section->name, "settings") == 0)
        {
            editor_settings_read_section(&command_line->settings, section, &problems);
        }
        else if (strcmp(section->name, "startup") == 0)
        {
            if (is_global)
            {
                read_startup(command_line, section, &problems);
            }
            else
            {
                strlist_add(&problems, "[startup] is only read from the global blite.cfg");
            }
        }
    }
    if (problems.length > 0)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%s: ", name);
        for (int i = 0; i < problems.length; i++)
        {
            sb_append(&message, i > 0 ? "; " : "");
            sb_append(&message, problems.data[i]);
        }
        sb_append_char(&message, '.');
        strlist_add_owned(&command_line->messages, sb_take(&message));
    }
    strlist_free(&problems);
}

void command_line_parse(CommandLine *command_line, const StringList *arguments, const ConfigFile *global,
                        const ConfigFile *project)
{
    command_line->action = START_EDIT;
    editor_settings_init(&command_line->settings);
    strlist_init(&command_line->files);
    strlist_init(&command_line->messages);
    strlist_init(&command_line->startup);
    command_line->start_line = 0;
    command_line->read_only = 0;
    command_line->error_message[0] = '\0';
    StringList flags;
    strlist_init(&flags);
    read_flags(&flags);
    int go_on = parse_arguments(command_line, &flags);
    strlist_free(&flags);
    if (!go_on)
    {
        return;
    }
    if (global != NULL)
    {
        apply_config_file(command_line, global, config_file_path(global), 1);
    }
    if (project != NULL)
    {
        apply_config_file(command_line, project, CONFIG_FILE_PROJECT_NAME, 0);
    }
    parse_arguments(command_line, arguments);
}

void command_line_free(CommandLine *command_line)
{
    strlist_free(&command_line->files);
    strlist_free(&command_line->messages);
    strlist_free(&command_line->startup);
}
