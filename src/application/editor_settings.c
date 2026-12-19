#include "editor_settings.h"

#include <stdio.h>
#include <string.h>

#include "foundation/string_builder.h"
#include "rendering/themes.h"

/* The keys of [settings], for reporting unknown ones. */
static const char *const setting_keys[] = {
    "tab-width", "use-tabs", "auto-indent", "backups", "strip-trailing", "syntax-coloring", "restore-session", "ruler",
    "theme", "colors",
};

void editor_settings_init(EditorSettings *settings)
{
    settings->tab_width = 8;
    settings->use_tabs = 1;
    settings->auto_indent = 1;
    settings->create_backups = 1;
    settings->strip_trailing = 0;
    strcpy(settings->theme_name, THEMES_DEFAULT_NAME);
    settings->has_color_depth = 0;
    settings->color_depth = COLOR_DEPTH_16;
    settings->syntax_coloring = 1;
    settings->use_session = 1;
    settings->show_borders = 1;
    settings->ruler_column = 0;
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

static void read_ruler(EditorSettings *settings, const KeyValueSection *section, StringList *problems)
{
    const char *text = key_value_section_get(section, "ruler");
    if (text == NULL)
    {
        return;
    }
    if (strcmp(text, "off") == 0)
    {
        settings->ruler_column = 0;
        return;
    }
    int column;
    if (key_value_section_get_int(section, "ruler", 0, EDITOR_SETTINGS_MAX_RULER_COLUMN, &column) == KEY_VALUE_VALID)
    {
        settings->ruler_column = column;
        return;
    }
    char expected[64];
    snprintf(expected, sizeof(expected), "1 to %d or off", EDITOR_SETTINGS_MAX_RULER_COLUMN);
    report(problems, "ruler", expected);
}

static void read_theme(EditorSettings *settings, const KeyValueSection *section, StringList *problems)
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
    snprintf(settings->theme_name, sizeof(settings->theme_name), "%s", theme->name);
}

static void read_colors(EditorSettings *settings, const KeyValueSection *section, StringList *problems)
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
    settings->has_color_depth = 1;
    settings->color_depth = depth;
}

void editor_settings_read_section(EditorSettings *settings, const KeyValueSection *section, StringList *problems)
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
        settings->tab_width = tab_width;
    }
    else if (result == KEY_VALUE_INVALID)
    {
        char expected[32];
        snprintf(expected, sizeof(expected), "1 to %d", EDITOR_SETTINGS_MAX_TAB_WIDTH);
        report(problems, "tab-width", expected);
    }
    read_yes_no(section, "use-tabs", &settings->use_tabs, problems);
    read_yes_no(section, "auto-indent", &settings->auto_indent, problems);
    read_yes_no(section, "backups", &settings->create_backups, problems);
    read_yes_no(section, "strip-trailing", &settings->strip_trailing, problems);
    read_yes_no(section, "syntax-coloring", &settings->syntax_coloring, problems);
    read_yes_no(section, "restore-session", &settings->use_session, problems);
    read_ruler(settings, section, problems);
    read_theme(settings, section, problems);
    read_colors(settings, section, problems);
}
