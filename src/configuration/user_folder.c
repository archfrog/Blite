#include "user_folder.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "platform/file_system.h"

char *user_folder_path(void)
{
#ifndef _WIN32
    const char *config = getenv("XDG_CONFIG_HOME");
    if (config != NULL && config[0] != '\0')
    {
        return fs_join(config, "blite");
    }
    const char *home = getenv("HOME");
#else
    const char *home = getenv("USERPROFILE");
#endif
    if (home == NULL || home[0] == '\0')
    {
        return NULL;
    }
    char *config_folder = fs_join(home, ".config");
    char *folder = fs_join(config_folder, "blite");
    free(config_folder);
    return folder;
}

char *user_folder_state_path(void)
{
#ifndef _WIN32
    const char *state = getenv("XDG_STATE_HOME");
    if (state != NULL && state[0] != '\0')
    {
        return fs_join(state, "blite");
    }
    const char *home = getenv("HOME");
    if (home == NULL || home[0] == '\0')
    {
        return NULL;
    }
    char *local = fs_join(home, ".local");
    char *state_folder = fs_join(local, "state");
    char *folder = fs_join(state_folder, "blite");
    free(local);
    free(state_folder);
    return folder;
#else
    const char *local = getenv("LOCALAPPDATA");
    if (local == NULL || local[0] == '\0')
    {
        return NULL;
    }
    return fs_join(local, "Blite");
#endif
}
