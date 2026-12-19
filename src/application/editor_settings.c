#include "editor_settings.h"

#include <stdio.h>
#include <string.h>

#include "foundation/string_builder.h"
#include "rendering/themes.h"

/* The keys of [settings], for reporting unknown ones. */
static const char *const setting_keys[] = {
    "tab-width", "use-tabs", "auto-indent", "backups", "auto-reload", "strip-trailing", "syntax-coloring", "borders",
    "restore-session", "ruler", "theme", "colors",
};

void editor_settings_init(EditorSettings *self)
{
    self->tab_width = 8;
    self->use_tabs = 1;
    self->auto_indent = 1;
    self->create_backups = 1;
    self->auto_reload = 1;
    self->strip_trailing = 0;
    strcpy(self->theme_name, THEMES_DEFAULT_NAME);
    self->has_color_depth = 0;
    self->color_depth = COLOR_DEPTH_16;
    self->syntax_coloring = 1;
    self->use_session = 1;
    self->show_borders = 1;
    self->ruler_column = 0;
}

static void report(StringList *problems, const char *key, const char *expected)
{
    StringBuilder problem;
    sb_init(&problem);
    sb_append_format(&problem, "%s must be %s", key, expected);
    strlist_add_owned(problems, sb_take(&problem));
}

/* Reads a yes/no setting; reports a bad value and leaves *value unchanged. */
static void read_yes_no(const KeyValueSection *section, const char *key, int *value, StringList *problems)
{
    if (key_value_section_get_yes_no(section, key, value) == KEY_VALUE_INVALID)
    {
        report(problems, key, "yes or no");
    }
}

static int is_known_key(const char *key)
{
    for (size_t i = 0; i < sizeof setting_keys / sizeof setting_keys[0]; i++)
    {
        if (strcmp(key, setting_keys[i]) == 0)
        {
            return 1;
        }
    }
    return 0;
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
    self->has_color_depth = 1;
    self->color_depth = depth;
}

void editor_settings_read_section(EditorSettings *self, const KeyValueSection *section, StringList *problems)
{
    for (int i = 0; i < section->keys.length; i++)
    {
        if (!is_known_key(section->keys.data[i]))
        {
            StringBuilder problem;
            sb_init(&problem);
            sb_append_format(&problem, "unknown setting %s", section->keys.data[i]);
            strlist_add_owned(problems, sb_take(&problem));
        }
    }
    int tab_width;
    KeyValueResult result = key_value_section_get_int(section, "tab-width", 1, EDITOR_SETTINGS_MAX_TAB_WIDTH, &tab_width);
    if (result == KEY_VALUE_VALID)
    {
        self->tab_width = tab_width;
    }
    else if (result == KEY_VALUE_INVALID)
    {
        char expected[32];
        snprintf(expected, sizeof(expected), "1 to %d", EDITOR_SETTINGS_MAX_TAB_WIDTH);
        report(problems, "tab-width", expected);
    }
    read_yes_no(section, "use-tabs", &self->use_tabs, problems);
    read_yes_no(section, "auto-indent", &self->auto_indent, problems);
    read_yes_no(section, "backups", &self->create_backups, problems);
    read_yes_no(section, "auto-reload", &self->auto_reload, problems);
    read_yes_no(section, "strip-trailing", &self->strip_trailing, problems);
    read_yes_no(section, "syntax-coloring", &self->syntax_coloring, problems);
    read_yes_no(section, "borders", &self->show_borders, problems);
    read_yes_no(section, "restore-session", &self->use_session, problems);
    read_ruler(self, section, problems);
    read_theme(self, section, problems);
    read_colors(self, section, problems);
}
