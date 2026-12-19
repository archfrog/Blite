#include "config_file.h"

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
    ConfigFile *file = mem_zalloc(sizeof(ConfigFile));
    file->path = fs_full_path(path);
    file->folder = fs_directory_name(file->path);
    size_t length;
    char *text = fs_read_all(file->path, &length);
    if (text == NULL)
    {
        StringBuilder problem;
        sb_init(&problem);
        sb_append_format(&problem, "Cannot read %s (%s); it is not used.", file->path, fs_last_error());
        file->problem = sb_take(&problem);
        file->contents = key_value_file_parse("", 0);
        return file;
    }
    file->contents = key_value_file_parse(text, length);
    free(text);
    return file;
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
    int failed = !fs_file_exists(path) && fs_write_all(path, "", 0) != 0;
    free(path);
    return failed ? -1 : 0;
}

void config_file_free(ConfigFile *file)
{
    if (file == NULL)
    {
        return;
    }
    free(file->folder);
    free(file->path);
    free(file->problem);
    key_value_file_free(file->contents);
    free(file);
}

const char *config_file_folder(const ConfigFile *file)
{
    return file->folder;
}

const char *config_file_path(const ConfigFile *file)
{
    return file->path;
}

const char *config_file_problem(const ConfigFile *file)
{
    return file->problem;
}

const KeyValueFile *config_file_contents(const ConfigFile *file)
{
    return file->contents;
}
