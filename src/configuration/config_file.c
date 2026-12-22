#include "config_file.h"

#include <stdbool.h>
#include <stdlib.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"

struct ConfigFile
{
    char *folder;           /* owned */
    char *path;             /* owned */
    char *problem;          /* owned; NULL if the file was read */
    KeyValueFile *contents; /* owned */
};

ConfigFile *config_file_read(const char *path)
{
    if (!fs_file_exists(path))
    {
        return NULL;
    }
    ConfigFile *self = mem_zalloc(sizeof(ConfigFile));
    self->path = fs_full_path(path);
    self->folder = fs_directory_name(self->path);
    size_t length;
    char *text = fs_read_all(self->path, &length);
    if (text == NULL)
    {
        StringBuilder problem;
        sb_init(&problem);
        sb_append_format(&problem, "Cannot read %s (%s); it is not used.", self->path, fs_last_error());
        self->problem = sb_take(&problem);
        self->contents = key_value_file_parse("", 0);
        return self;
    }
    self->contents = key_value_file_parse(text, length);
    free(text);
    return self;
}

ConfigFile *config_file_find_project(const char *folder)
{
    char *candidate = fs_full_path(folder);
    for (;;)
    {
        char *path = fs_join(candidate, CONFIG_FILE_PROJECT_NAME);
        ConfigFile *file = config_file_read(path);
        free(path);
        if (file != NULL)
        {
            free(candidate);
            return file;
        }
        char *parent = fs_parent_folder(candidate);
        free(candidate);
        if (parent == NULL)
        {
            return NULL; /* searched up to the root */
        }
        candidate = parent;
    }
}

int config_file_create_project(const char *folder)
{
    char *path = fs_join(folder, CONFIG_FILE_PROJECT_NAME);
    bool failed = !fs_file_exists(path) && fs_write_all(path, "", 0) != 0;
    free(path);
    return failed ? -1 : 0;
}

void config_file_free(ConfigFile *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->folder);
    free(self->path);
    free(self->problem);
    key_value_file_free(self->contents);
    free(self);
}

const char *config_file_folder(const ConfigFile *self)
{
    return self->folder;
}

const char *config_file_path(const ConfigFile *self)
{
    return self->path;
}

const char *config_file_problem(const ConfigFile *self)
{
    return self->problem;
}

const KeyValueFile *config_file_contents(const ConfigFile *self)
{
    return self->contents;
}
