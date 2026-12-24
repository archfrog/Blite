#include "editor_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"
#include "rendering/themes.h"

/* The keys of [settings], for reporting unknown ones. */
static const char *const setting_keys[] = {
    "tab_width", "use_tabs", "line_ending", "auto_indent", "backups", "auto_reload", "clipboard", "strip_trailing",
    "strip_empty_lines", "syntax_coloring", "show_tabs", "highlight_line", "borders", "restore_session", "ruler", "autosave",
    "theme", "colors", "syntax_folder",
};

void editor_settings_init(EditorSettings *self)
{
    self->tab_width = 8;
    self->use_tabs = true;
    self->line_ending = line_ending_default(); /* LF, but CRLF on Windows */
    self->auto_indent = true;
    self->create_backups = false; /* Off by default since 2.1.0 (Mikael's choice): .bak files clutter the folders. */
    self->auto_reload = true;
    self->use_clipboard = true;
    self->strip_trailing = false;
    self->strip_empty_lines = true;
    self->show_tabs = false;
    self->highlight_line = true;
    strcpy(self->theme_name, THEMES_DEFAULT_NAME);
    self->has_color_depth = false;
    self->color_depth = COLOR_DEPTH_16;
    self->syntax_coloring = true;
    self->use_session = true;
    self->show_borders = true;
    self->ruler_column = 0;
    self->autosave_seconds = EDITOR_SETTINGS_DEFAULT_AUTOSAVE_SECONDS;
    self->syntax_folder = NULL;
}

void editor_settings_free(EditorSettings *self)
{
    free(self->syntax_folder);
    self->syntax_folder = NULL;
}

bool editor_settings_set_syntax_folder(EditorSettings *self, const char *path)
{
    char *folder = NULL;
    if (strcmp(path, "off") != 0)
    {
        folder = file_names_expand_home(path);
        if (folder[0] == '\0' || !fs_directory_exists(folder))
        {
            free(folder);
            return false;
        }
    }
    free(self->syntax_folder);
    self->syntax_folder = folder;
    return true;
}

static void report(StringList *problems, const char *key, const char *expected)
{
    StringBuilder problem;
    sb_init(&problem);
    sb_append_format(&problem, "%s must be %s", key, expected);
    strlist_add_owned(problems, sb_take(&problem));
}

/* Reads a yes/no (or on/off) setting; reports a bad value and leaves *value unchanged. */
static void read_yes_no(const KeyValueSection *section, const char *key, bool *value, StringList *problems)
{
    const char *text = key_value_section_get(section, key);
    if (text == NULL)
    {
        return;
    }
    if (strcmp(text, "yes") == 0 || strcmp(text, "on") == 0)
    {
        *value = true;
    }
    else if (strcmp(text, "no") == 0 || strcmp(text, "off") == 0)
    {
        *value = false;
    }
    else
    {
        report(problems, key, "yes or no");
    }
}

static bool is_known_key(const char *key)
{
    for (size_t i = 0; i < sizeof setting_keys / sizeof setting_keys[0]; i++)
    {
        if (strcmp(key, setting_keys[i]) == 0)
        {
            return true;
        }
    }
    return false;
}

static void read_ruler(EditorSettings *self, const KeyValueSection *section, StringList *problems)
{
    const char *text = key_value_section_get(section, "ruler");
    if (text == NULL)
    {
        return;
    }
    if (strcmp(text, "off") == 0)
    {
        self->ruler_column = 0;
        return;
    }
    int column;
    if (key_value_section_get_int(section, "ruler", 0, EDITOR_SETTINGS_MAX_RULER_COLUMN, &column) == KEY_VALUE_VALID)
    {
        self->ruler_column = column;
        return;
    }
    char expected[64];
    snprintf(expected, sizeof(expected), "1 to %d or off", EDITOR_SETTINGS_MAX_RULER_COLUMN);
    report(problems, "ruler", expected);
}

static void read_autosave(EditorSettings *self, const KeyValueSection *section, StringList *problems)
{
    const char *text = key_value_section_get(section, "autosave");
    if (text == NULL)
    {
        return;
    }
    if (strcmp(text, "off") == 0 || strcmp(text, "no") == 0)
    {
        self->autosave_seconds = 0;
        return;
    }
    int seconds;
    if (key_value_section_get_int(section, "autosave", 0, EDITOR_SETTINGS_MAX_AUTOSAVE_SECONDS, &seconds) == KEY_VALUE_VALID)
    {
        self->autosave_seconds = seconds;
        return;
    }
    char expected[64];
    snprintf(expected, sizeof(expected), "1 to %d seconds or off", EDITOR_SETTINGS_MAX_AUTOSAVE_SECONDS);
    report(problems, "autosave", expected);
}

static void read_theme(EditorSettings *self, const KeyValueSection *section, StringList *problems)
{
    const char *name = key_value_section_get(section, "theme");
    if (name == NULL)
    {
        return;
    }
    const Theme *theme = themes_find(name);
    if (theme == NULL)
    {
        StringBuilder expected;
        sb_init(&expected);
                themes_names(&expected);
        report(problems, "theme", sb_text(&expected));
        sb_free(&expected);
        return;
    }
    snprintf(self->theme_name, sizeof(self->theme_name), "%s", theme->name);
}

static void read_line_ending(EditorSettings *self, const KeyValueSection *section, StringList *problems)
{
    const char *text = key_value_section_get(section, "line_ending");
    if (text == NULL)
    {
        return;
    }
    LineEnding line_ending;
    if (!line_ending_parse(text, &line_ending))
    {
        report(problems, "line_ending", "lf, crlf or cr");
        return;
    }
    self->line_ending = line_ending;
}

static void read_colors(EditorSettings *self, const KeyValueSection *section, StringList *problems)
{
    const char *text = key_value_section_get(section, "colors");
    if (text == NULL)
    {
        return;
    }
    ColorDepth depth;
    if (!color_depth_parse(text, &depth))
    {
        report(problems, "colors", "16 or 256");
        return;
    }
    self->has_color_depth = true;
    self->color_depth = depth;
}

static void read_syntax_folder(EditorSettings *self, const KeyValueSection *section, bool is_global, StringList *problems)
{
    const char *text = key_value_section_get(section, "syntax_folder");
    if (text == NULL)
    {
        return;
    }
    if (!is_global)
    {
        strlist_add(problems, "syntax_folder is only read from the global blite.cfg");
        return;
    }
    char *path = file_names_from_portable(text);
    bool is_unambiguous = file_names_starts_with_home(text) || fs_is_rooted(path) || strcmp(text, "off") == 0;
    if (!is_unambiguous || !editor_settings_set_syntax_folder(self, path))
    {
        report(problems, "syntax_folder", "off or an existing folder that starts with ~/ or is a full path");
    }
    free(path);
}

/* A copy of the section with '_' for every '-' in the names: Blite 2.0 wrote tab_width as tab-width. */
static void copy_with_current_names(KeyValueSection *copy, const KeyValueSection *section)
{
    key_value_section_init(copy, section->name, section->line_number);
    for (int i = 0; i < section->keys.length; i++)
    {
        char *key = mem_strdup(section->keys.data[i]);
        for (char *p = key; *p != '\0'; p++)
        {
            *p = *p == '-' ? '_' : *p;
        }
        key_value_section_add(copy, key, section->values.data[i]);
        free(key);
    }
}

void editor_settings_read_section(EditorSettings *self, const KeyValueSection *file_section, bool is_global, StringList *problems)
{
    KeyValueSection current;
    copy_with_current_names(&current, file_section);
    const KeyValueSection *section = &current;
    for (int i = 0; i < section->keys.length; i++)
    {
        if (!is_known_key(section->keys.data[i]))
        {
            StringBuilder problem;
            sb_init(&problem);
            sb_append_format(&problem, "unknown setting %s", file_section->keys.data[i]);
            strlist_add_owned(problems, sb_take(&problem));
        }
    }
    int tab_width;
    KeyValueResult result = key_value_section_get_int(section, "tab_width", 1, EDITOR_SETTINGS_MAX_TAB_WIDTH, &tab_width);
    if (result == KEY_VALUE_VALID)
    {
        self->tab_width = tab_width;
    }
    else if (result == KEY_VALUE_INVALID)
    {
        char expected[32];
        snprintf(expected, sizeof(expected), "1 to %d", EDITOR_SETTINGS_MAX_TAB_WIDTH);
        report(problems, "tab_width", expected);
    }
    read_yes_no(section, "use_tabs", &self->use_tabs, problems);
    read_line_ending(self, section, problems);
    read_yes_no(section, "auto_indent", &self->auto_indent, problems);
    read_yes_no(section, "backups", &self->create_backups, problems);
    read_yes_no(section, "auto_reload", &self->auto_reload, problems);
    read_yes_no(section, "clipboard", &self->use_clipboard, problems);
    read_yes_no(section, "strip_trailing", &self->strip_trailing, problems);
    read_yes_no(section, "strip_empty_lines", &self->strip_empty_lines, problems);
    read_yes_no(section, "show_tabs", &self->show_tabs, problems);
    read_yes_no(section, "highlight_line", &self->highlight_line, problems);
    read_yes_no(section, "syntax_coloring", &self->syntax_coloring, problems);
    read_yes_no(section, "borders", &self->show_borders, problems);
    read_yes_no(section, "restore_session", &self->use_session, problems);
    read_ruler(self, section, problems);
    read_autosave(self, section, problems);
    read_theme(self, section, problems);
    read_colors(self, section, problems);
    read_syntax_folder(self, section, is_global, problems);
    key_value_section_free(&current);
}
