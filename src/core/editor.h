#ifndef BLITE_EDITOR_H
#define BLITE_EDITOR_H

#include <stdbool.h>

#include "application/command_line.h"
#include "application/editor_settings.h"
#include "configuration/config_file.h"
#include "documents/cursor_position.h"
#include "documents/document_host.h"
#include "documents/view_state.h"
#include "editing/bookmark_table.h"
#include "editing/keymap.h"
#include "editing/scrap.h"
#include "foundation/string_list.h"
#include "highlighting/syntax_highlighter.h"
#include "input/input_queue.h"
#include "rendering/color_depth.h"
#include "rendering/screen.h"
#include "rendering/status_bar.h"
#include "rendering/theme.h"
#include "searching/document_searcher.h"
#include "searching/match_highlight.h"
#include "shared_clipboard.h"
#include "terminals/terminal.h"
#include "tiling/window_manager.h"

#define EDITOR_VERSION "2.2.1"
#define EDITOR_HOME_PAGE "https://brief-editor.org"
#define EDITOR_ISSUES_PAGE "https://github.com/archfrog/Blite/issues"
/* The command name recorded for typed characters. */
#define SELF_INSERT_COMMAND "self"
#define COMMAND_NAME_SIZE 48

struct DocumentList;
struct EditorRenderer;
struct Prompter;
struct PopupList;
struct HelpBrowser;
struct Session;
struct CursorCommands;
struct EditingCommands;
struct BlockCommands;
struct SearchCommands;
struct FileCommands;
struct FileReloader;
struct WindowCommands;
struct MacroCommands;
struct BookmarkCommands;
struct GeneralCommands;
struct ExtendedCommands;
struct NavigationCommands;

/*
 * The editor: owns the documents, windows, screen and command groups, and
 * runs the main loop (draw, read a key, dispatch it through the keymap).
 * Its fields are public, like the C# properties they come from.
 */
typedef struct Editor
{
    Terminal *terminal;
    EditorSettings *settings;
    Screen *screen;
    const Theme *theme;
    ColorDepth color_depth;
    SyntaxHighlighter *highlighter;
    struct DocumentList *documents;
    InputQueue input;
    StatusBar status;
    struct EditorRenderer *renderer;
    struct Prompter *prompter;
    struct PopupList *popup;
    struct HelpBrowser *help;
    Keymap *keymap;
    BookmarkTable bookmarks;
    DocumentSearcher *searcher;
    WindowManager *windows;
    struct Session *session;
    struct RecoveryStore *recovery; /* the recovery files of this Blite's modified buffers */
    DocumentHost host;

    struct CursorCommands *cursor;
    struct EditingCommands *editing;
    struct BlockCommands *blocks;
    struct SearchCommands *search;
    struct FileCommands *files;
    struct FileReloader *reloader;
    struct WindowCommands *window_commands;
    struct MacroCommands *macros;
    struct BookmarkCommands *bookmark_commands;
    struct GeneralCommands *general;
    struct ExtendedCommands *extended;
    struct NavigationCommands *navigation;

    bool insert_mode;
    Scrap *scrap;               /* NULL when empty */
    SharedClipboard clipboard;  /* not used with --no-clipboard */
    bool has_highlight;
    MatchHighlight highlight;
    char current_command[COMMAND_NAME_SIZE];
    char last_command[COMMAND_NAME_SIZE];
    bool quit_requested;
    bool autosave_failed;        /* a recovery file could not be written, and the popup has said so: not again until one can */
    bool shows_autosave_failure; /* the main loop shows that popup between commands, not inside the wait for input */
    StringList open_errors;      /* files named at the start that could not be opened: the main loop shows each in a popup */
    int command_sequence;
    CursorPosition command_start_cursor;
    /* Where the command sequence started, for undo; only valid while that window shows that document. */
    const EditorWindow *view_window;
    int view_document_id;
    ViewState view_before;
    bool is_view_recorded; /* Nothing is left to record: undo and redo set it, as they are no undo steps themselves. */
} Editor;

Editor *editor_new(Terminal *terminal, EditorSettings *settings);
void editor_free(Editor *self);
/* Adds the names of all bound keys ("M-Left", "F5"), sorted, to `names`; for --check-manual. */
void editor_key_names(StringList *names);
/*
 * Restores the session's buffers, windows and bookmarks, then opens the command line's files, the first of which is shown in the
 * current window, and then the global file's [startup] files. The session comes from `project` (NULL: no project file). The
 * command line's messages (such as problems with the configuration files) are shown on the status line with any of the editor's
 * own.
 */
void editor_start(Editor *self, const CommandLine *command_line, const ConfigFile *project);
void editor_run(Editor *self);
void editor_dispatch(Editor *self, InputEvent *input);
void editor_request_quit(Editor *self);
void editor_change_colors(Editor *self, const Theme *theme, ColorDepth depth);
/* Writes the session file (if sessions are on). Returns 0, or -1 with a message in *error (malloc'd). */
int editor_save_session(Editor *self, char **error);
EditorWindow *editor_current_window(const Editor *self);
Document *editor_current_document(const Editor *self);
/*
 * Begins a new undo step for a change that is not a command's own, with the cursor that undo goes back to. What the user types
 * next is a step of its own again.
 */
void editor_begin_undo_step(Editor *self, CursorPosition cursor);
/* Takes text that another program has put on the clipboard since the last copy as the scrap. Call this before using the scrap. */
void editor_refresh_scrap(Editor *self);
/* Replaces the scrap (takes ownership), and puts it on the clipboard. */
void editor_set_scrap(Editor *self, Scrap *scrap);
void editor_set_highlight(Editor *self, Document *document, TextPosition start, TextPosition end);
void editor_clear_highlight(Editor *self);

#endif
