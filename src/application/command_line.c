#include "command_line.h"

#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/editor.h"
#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"
#include "rendering/themes.h"

const char *const command_line_usage =
    "Blite \xE2\x80\x94 a supercharged, portable BRIEF-style console editor in a single file\n"
    "\n"
    "usage: blite [options] [+line] [file ...]\n"
    "\n"
    "Files may be wildcard patterns such as *.cs or src/**/*.cs.\n"
    "In a project, its last session is restored first (see .blite.cfg).\n"
    "\n"
    "  +N                     go to line N of the first file\n"
    "  -h, --help             this help\n"
    "  -n, --no-restore       don't restore or save the project's session (short for\n"
    "                         --no-restore-session)\n"
    "  -r, --readonly         open the files named after it read-only\n"
    "  -s, --new-session      make the current folder a project that keeps a session:\n"
    "                         create .blite.cfg in it, unless it has one\n"
    "  -t, --tab-width N      tab width (default 8: stops at 9, 17, 25 ...)\n"
    "  -v, --version          version\n"
    "  -w, --writable         open the files named after it writable, as without -r\n"
    "                         (also --no-readonly)\n"
    "\n"
    "  --autosave N           after N seconds without a key, keep the changes of\n"
    "                         modified buffers in recovery files (default 30;\n"
    "                         off: never)\n"
    "  --check-manual         report what is wrong with the built-in manual\n"
    "  --check-syntax         report syntax-file patterns that cannot be used\n"
    "  --colors N             16 or 256 colors (default: from TERM; 256 on Windows)\n"
    "  --line-ending KIND     lf, crlf or cr: for new files and files without any\n"
    "                         line ending (default lf; crlf on Windows)\n"
    "  --ruler N              show a vertical ruler at column N (off: none)\n"
    "  --syntax-folder DIR    use the .nanorc files in this folder and those below it\n"
    "                         before the built-in syntaxes (off: none)\n"
    "  --theme NAME           color theme: brief (white on blue, the default),\n"
    "                         dark (nano's colors), light, or mono (the terminal's own)\n"
    "\n"
    "Each of these also has a --no- form, such as --no-auto-indent:\n"
    "  --auto-indent          indent a new line as the one above (default on)\n"
    "  --auto-reload          read files changed by other programs again (default on)\n"
    "  --backups              keep the old version of a saved file as .bak (default off)\n"
    "  --borders              borders on all sides of the windows (default on; off: titles)\n"
    "  --clipboard            copy to and paste from the system's clipboard (default on)\n"
    "  --highlight-line       highlight the line with the cursor (default on; needs\n"
    "                         256 colors)\n"
    "  --restore-session      restore and save the project's session (default on;\n"
    "                         --restore and --no-restore for short)\n"
    "  --show-tabs            show tab characters as an arrow and dots (default off)\n"
    "  --strip-empty-lines    remove empty lines at the end of the file when saving\n"
    "                         (default on; diff and patch files keep theirs)\n"
    "  --strip-trailing       remove trailing whitespace when saving (default off;\n"
    "                         Markdown, diff and patch files keep theirs)\n"
    "  --syntax-coloring      color the text by its syntax (default on)\n"
    "  --use-tabs             insert tab characters, not spaces (default on)\n"
    "\n"
    "  --                     ignore options from here on; file names may start with -\n"
    "\n"
    "Options can also be given in the BLITE_FLAGS environment variable, and\n"
    "settings in ~/.config/blite/blite.cfg and the project file .blite.cfg,\n"
    "each overriding the one before; the command line wins over all of them.\n"
    "Press Alt+H inside the editor for the help.\n"
    "\n"
    "Home page: " EDITOR_HOME_PAGE;

static bool parse_int(const char *text, int *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX)
        return false;
    *value = (int)parsed;
    return true;
}

static void report_error(CommandLine *self, const char *format, ...)
{
    self->action = START_REPORT_ERROR;
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(self->error_message, sizeof(self->error_message), format, arguments);
    va_end(arguments);
}

/* ---- options with a value; each returns false (with an error) for a bad one ---- */

static bool set_tab_width(CommandLine *self, const char *value)
{
    int width;
    if (!parse_int(value, &width) || width < 1 || width > EDITOR_SETTINGS_MAX_TAB_WIDTH)
    {
        report_error(self, "--tab-width must be 1 to %d", EDITOR_SETTINGS_MAX_TAB_WIDTH);
        return false;
    }
    self->settings.tab_width = width;
    return true;
}

static bool set_ruler_column(CommandLine *self, const char *value)
{
    int column = 0;
    if (strcmp(value, "off") != 0 &&
        (!parse_int(value, &column) || column < 0 || column > EDITOR_SETTINGS_MAX_RULER_COLUMN))
    {
        report_error(self, "--ruler must be a column from 1 to %d, or off", EDITOR_SETTINGS_MAX_RULER_COLUMN);
        return false;
    }
    self->settings.ruler_column = column;
    return true;
}

static bool set_autosave(CommandLine *self, const char *value)
{
    int seconds = 0;
    if (strcmp(value, "off") != 0 &&
        (!parse_int(value, &seconds) || seconds < 0 || seconds > EDITOR_SETTINGS_MAX_AUTOSAVE_SECONDS))
    {
        report_error(self, "--autosave must be 1 to %d seconds, or off", EDITOR_SETTINGS_MAX_AUTOSAVE_SECONDS);
        return false;
    }
    self->settings.autosave_seconds = seconds;
    return true;
}

static bool set_theme(CommandLine *self, const char *value)
{
    const Theme *theme = themes_find(value);
    if (theme == NULL)
    {
        StringBuilder names;
        sb_init(&names);
        themes_names(&names);
        report_error(self, "unknown theme %s (known: %s)", value, sb_text(&names));
        sb_free(&names);
        return false;
    }
    snprintf(self->settings.theme_name, sizeof(self->settings.theme_name), "%s", theme->name);
    return true;
}

static bool set_line_ending(CommandLine *self, const char *value)
{
    LineEnding line_ending;
    if (!line_ending_parse(value, &line_ending))
    {
        report_error(self, "--line-ending must be lf, crlf or cr");
        return false;
    }
    self->settings.line_ending = line_ending;
    return true;
}

static bool set_colors(CommandLine *self, const char *value)
{
    ColorDepth depth;
    if (!color_depth_parse(value, &depth))
    {
        report_error(self, "--colors must be 16 or 256");
        return false;
    }
    self->settings.has_color_depth = true;
    self->settings.color_depth = depth;
    return true;
}

static bool set_syntax_folder(CommandLine *self, const char *value)
{
    if (!editor_settings_set_syntax_folder(&self->settings, value))
    {
        report_error(self, "--syntax-folder must be an existing folder, or off: %s", value);
        return false;
    }
    return true;
}

typedef struct ValueOption
{
    const char *name;
    const char *short_name; /* such as "-t", only for what is typed routinely; NULL if none */
    bool (*set)(CommandLine *command_line, const char *value);
} ValueOption;

static const ValueOption value_options[] = {
    { "--autosave", NULL, set_autosave },
    { "--colors", NULL, set_colors },
    { "--line-ending", NULL, set_line_ending },
    { "--ruler", NULL, set_ruler_column },
    { "--syntax-folder", NULL, set_syntax_folder },
    { "--tab-width", "-t", set_tab_width },
    { "--theme", NULL, set_theme },
};

/* Whether the first `length` characters of an argument are exactly `name`. */
static bool is_named(const char *argument, size_t length, const char *name)
{
    return name != NULL && strlen(name) == length && strncmp(argument, name, length) == 0;
}

/* The option with a value that `argument` is: "--ruler", "--ruler=132", "-t" or "-t=4"; NULL if it is none of them. */
static const ValueOption *find_value_option(const char *argument)
{
    size_t length = strcspn(argument, "=");
    for (size_t i = 0; i < sizeof value_options / sizeof value_options[0]; i++)
    {
        if (is_named(argument, length, value_options[i].name) || is_named(argument, length, value_options[i].short_name))
            return &value_options[i];
    }
    return NULL;
}

/* ---- options without a value ---- */

/* Handles "--backups", "--no-backups" and the other on/off options; returns false if `argument` is none of them. */
static bool parse_switch(EditorSettings *settings, const char *argument)
{
    const struct
    {
        const char *name;
        bool *value;
    } switches[] = {
        { "auto-indent", &settings->auto_indent },
        { "auto-reload", &settings->auto_reload },
        { "backups", &settings->create_backups },
        { "borders", &settings->show_borders },
        { "clipboard", &settings->use_clipboard },
        { "highlight-line", &settings->highlight_line },
        { "restore", &settings->use_session }, /* short for restore-session, as it is typed */
        { "restore-session", &settings->use_session },
        { "show-tabs", &settings->show_tabs },
        { "strip-empty-lines", &settings->strip_empty_lines },
        { "strip-trailing", &settings->strip_trailing },
        { "syntax-coloring", &settings->syntax_coloring },
        { "use-tabs", &settings->use_tabs },
    };
    if (strncmp(argument, "--", 2) != 0)
        return false;
    const char *name = argument + 2;
    bool value = true;
    if (strncmp(name, "no-", 3) == 0)
    {
        name += 3;
        value = false;
    }
    for (size_t i = 0; i < sizeof switches / sizeof switches[0]; i++)
    {
        if (strcmp(name, switches[i].name) == 0)
        {
            *switches[i].value = value;
            return true;
        }
    }
    return false;
}

/* Adds a file named on the command line, with what the last -r or -w before it asked. */
static void add_file(CommandLine *self, const char *name)
{
    intlist_add(&self->file_access, (int)self->access);
    strlist_add(&self->files, name);
}

static bool is_option(const char *argument, const char *short_form, const char *long_form)
{
    return strcmp(argument, short_form) == 0 || strcmp(argument, long_form) == 0;
}

/* Handles an argument that takes no value; returns false when parsing stops (an action other than editing, or an error). */
static bool parse_argument(CommandLine *self, const char *argument)
{
    int line;
    if (argument[0] == '+' && argument[1] != '\0' && parse_int(argument + 1, &line))
    {
        self->start_line = line;
        return true;
    }
    if (argument[0] != '-' || argument[1] == '\0')
    {
        add_file(self, argument);
        return true;
    }
    if (is_option(argument, "-h", "--help"))
    {
        self->action = START_SHOW_HELP;
        return false;
    }
    if (is_option(argument, "-v", "--version"))
    {
        self->action = START_SHOW_VERSION;
        return false;
    }
    if (strcmp(argument, "--check-manual") == 0)
    {
        self->action = START_CHECK_MANUAL;
        return true;
    }
    if (strcmp(argument, "--check-syntax") == 0)
    {
        self->action = START_CHECK_SYNTAX;
        return true; /* --syntax-folder may follow */
    }
    bool asks_read_only = is_option(argument, "-r", "--readonly");
    /* --writable is -w's name; --no-readonly, the --no- form every on/off option has, means the same. */
    if (asks_read_only || is_option(argument, "-w", "--writable") || strcmp(argument, "--no-readonly") == 0)
    {
        self->access = asks_read_only ? ACCESS_READ_ONLY : ACCESS_WRITABLE;
        return true;
    }
    if (is_option(argument, "-s", "--new-session"))
    {
        self->new_session = true;
        return true;
    }
    if (parse_switch(&self->settings, strcmp(argument, "-n") == 0 ? "--no-restore" : argument))
        return true;
    report_error(self, "unknown option %s (see blite --help)", argument);
    return false;
}

/* Parses a list of arguments; returns false if parsing stopped (an action other than editing, or an error). */
static bool parse_arguments(CommandLine *self, const StringList *arguments)
{
    for (int i = 0; i < arguments->length; i++)
    {
        const char *argument = arguments->data[i];
        if (strcmp(argument, "--") == 0)
        {
            for (int j = i + 1; j < arguments->length; j++)
                add_file(self, arguments->data[j]);
            return true;
        }
        const ValueOption *option = find_value_option(argument);
        if (option == NULL)
        {
            if (!parse_argument(self, argument))
                return false;
            continue;
        }
        const char *equals = strchr(argument, '=');
        if (equals == NULL && i + 1 >= arguments->length)
        {
            report_error(self, "%s needs a value", option->name);
            return false;
        }
        if (equals == NULL)
            i++;
        if (!option->set(self, equals != NULL ? equals + 1 : arguments->data[i]))
            return false;
    }
    return true;
}

/* Splits BLITE_FLAGS at spaces. */
static void read_flags(StringList *flags)
{
    const char *text = getenv(COMMAND_LINE_FLAGS_VARIABLE);
    if (text == NULL)
        return;
    const char *p = text;
    while (*p != '\0')
    {
        while (*p == ' ')
            p++;
        const char *end = p;
        while (*end != '\0' && *end != ' ')
            end++;
        if (end > p)
            strlist_add_owned(flags, mem_strndup(p, (size_t)(end - p)));
        p = end;
    }
}

/*
 * Parses the options in BLITE_FLAGS; returns false if parsing stopped. --new-session is refused there: it would make every folder
 * Blite starts in a project.
 */
static bool parse_flags(CommandLine *self)
{
    StringList flags;
    strlist_init(&flags);
    read_flags(&flags);
    bool go_on = parse_arguments(self, &flags);
    strlist_free(&flags);
    if (self->action == START_REPORT_ERROR)
    {
        char message[sizeof(self->error_message)];
        snprintf(message, sizeof(message), "%s", self->error_message);
        report_error(self, COMMAND_LINE_FLAGS_VARIABLE ": %s", message);
        return false;
    }
    if (self->new_session)
    {
        report_error(self, "--new-session cannot be used in " COMMAND_LINE_FLAGS_VARIABLE);
        return false;
    }
    return go_on;
}

/*
 * Reads a [startup] section: "open = PATH" lines naming files to open at every start. A path must start with "~" or be
 * absolute, since a relative one would depend on the folder Blite starts in.
 */
static void read_startup(CommandLine *self, const KeyValueSection *section, StringList *problems)
{
    for (int i = 0; i < section->keys.length; i++)
    {
        const char *key = section->keys.data[i];
        const char *path = section->values.data[i];
        StringBuilder problem;
        sb_init(&problem);
        if (strcmp(key, "open") != 0)
            sb_append_format(&problem, "unknown [startup] key %s", key);
        else if (!file_names_starts_with_home(path) && !fs_is_rooted(path))
            sb_append_format(&problem, "[startup] file %s must start with ~/ or be a full path", path);
        else
            strlist_add(&self->startup, path);
        if (problem.length > 0)
            strlist_add_owned(problems, sb_take(&problem));
        else
            sb_free(&problem);
    }
}

/*
 * Applies a configuration file's [settings] sections, in order, and the global file's [startup] (`is_global`), and notes what
 * is wrong with the file in one message, such as ".blite.cfg: 1 line could not be read; unknown setting tab-size." (`name` is
 * how the message names the file).
 */
static void apply_config_file(CommandLine *self, const ConfigFile *file, const char *name, bool is_global)
{
    if (config_file_problem(file) != NULL)
    {
        strlist_add(&self->messages, config_file_problem(file));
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
            editor_settings_read_section(&self->settings, section, is_global, &problems);
        }
        else if (strcmp(section->name, "startup") == 0)
        {
            if (is_global)
                read_startup(self, section, &problems);
            else
                strlist_add(&problems, "[startup] is only read from the global blite.cfg");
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
        strlist_add_owned(&self->messages, sb_take(&message));
    }
    strlist_free(&problems);
}

void command_line_parse(CommandLine *self, const StringList *arguments, const ConfigFile *global,
                        const ConfigFile *project)
{
    self->action = START_EDIT;
    editor_settings_init(&self->settings);
    strlist_init(&self->files);
    intlist_init(&self->file_access);
    strlist_init(&self->messages);
    strlist_init(&self->startup);
    self->start_line = 0;
    self->access = ACCESS_UNSPECIFIED;
    self->new_session = false;
    self->error_message[0] = '\0';
    if (!parse_flags(self))
        return;
    if (global != NULL)
        apply_config_file(self, global, config_file_path(global), true);
    if (project != NULL)
        apply_config_file(self, project, CONFIG_FILE_PROJECT_NAME, false);
    parse_arguments(self, arguments);
}

void command_line_free(CommandLine *self)
{
    editor_settings_free(&self->settings);
    strlist_free(&self->files);
    intlist_free(&self->file_access);
    strlist_free(&self->messages);
    strlist_free(&self->startup);
}

AccessRequest command_line_file_access(const CommandLine *self, int index)
{
    return (AccessRequest)self->file_access.data[index];
}
