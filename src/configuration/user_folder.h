#ifndef BLITE_USER_FOLDER_H
#define BLITE_USER_FOLDER_H

/*
 * The user's Blite folder, which holds the global blite.cfg and the user's own syntax files (.nanorc files in its "syntax"
 * folder): ~/.config/blite on both Linux and Windows. On Linux, $XDG_CONFIG_HOME/blite if that variable is set; on Windows "~"
 * is %USERPROFILE%. Returns a malloc'd path, or NULL if the home folder is not known (no HOME or USERPROFILE).
 */
char *user_folder_path(void);
/*
 * The folder for what Blite keeps for itself between runs, such as recovery files: $XDG_STATE_HOME/blite on Linux, else
 * ~/.local/state/blite; %LOCALAPPDATA%\Blite on Windows. Returns a malloc'd path, or NULL if the home folder is not known.
 */
char *user_folder_state_path(void);

#endif
