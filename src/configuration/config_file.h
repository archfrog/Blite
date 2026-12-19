#ifndef BLITE_CONFIG_FILE_H
#define BLITE_CONFIG_FILE_H

#include <stddef.h>

#include "key_value_file.h"

/* The project file, in a project's top folder. */
#define CONFIG_FILE_PROJECT_NAME ".blite.cfg"
/* The global file, in the user's Blite folder (see user_folder.h). */
#define CONFIG_FILE_GLOBAL_NAME "blite.cfg"

/*
 * A Blite configuration file, read once at start. Both kinds are key = value files (see key_value_file.h) that only the user
 * creates, the project file also by asking Blite to with --new-session:
 *
 *   - the global file, ~/.config/blite/blite.cfg, holds the user's own [settings]. Blite only reads it.
 *   - a project file, ".blite.cfg" in a project's top folder, may override [settings] for the project and holds its session
 *     (see session.h), which Blite writes at exit.
 *
 * The settings and the session each take what they need from the parsed file.
 */
typedef struct ConfigFile ConfigFile;

/* Reads the file at `path`. Returns NULL if there is no such file; one that cannot be read is returned unreadable. */
ConfigFile *config_file_read(const char *path);
/*
 * Finds the project file in `folder` or the nearest folder above it that has one, and reads it. Returns NULL if there is
 * none.
 */
ConfigFile *config_file_find_project(const char *folder);
/*
 * Creates an empty project file in `folder`; one that is already there is left as it is. Returns 0, or -1 if it could not be
 * created (see fs_last_error).
 */
int config_file_create_project(const char *folder);
void config_file_free(ConfigFile *self);
/* The folder that holds the file. */
const char *config_file_folder(const ConfigFile *self);
/* The full path of the file. */
const char *config_file_path(const ConfigFile *self);
/* A message saying why the file could not be read, or NULL if it was read. An unreadable file must never be written. */
const char *config_file_problem(const ConfigFile *self);
/* The parsed file (empty if it could not be read); valid while the file lives. */
const KeyValueFile *config_file_contents(const ConfigFile *self);

#endif
