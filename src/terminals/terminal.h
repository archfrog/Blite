#ifndef BLITE_TERMINAL_H
#define BLITE_TERMINAL_H

#include <stdbool.h>
#include <stddef.h>

#include "cursor_shape.h"
#include "input_event.h"
#include "platform/file_watcher.h"

typedef struct TerminalSize
{
    int width;
    int height;
} TerminalSize;

typedef struct Terminal Terminal;

/* What the terminal shows while Blite has given it up to another program. */
typedef enum TerminalSuspension
{
    SUSPEND_TO_NORMAL_SCREEN, /* the screen from before Blite started, as a shell expects (Alt+Z) */
    SUSPEND_ON_EDITOR_SCREEN  /* Blite's own screen, cleared: what is written there goes when Blite ends (F10 run) */
} TerminalSuspension;

/* The operations of a terminal (the ITerminal interface). */
typedef struct TerminalOperations
{
    void (*close)(Terminal *terminal);
    void (*suspend)(Terminal *terminal, TerminalSuspension suspension);
    void (*resume)(Terminal *terminal);
    TerminalSize (*get_size)(Terminal *terminal);
    void (*write)(Terminal *terminal, const char *text, size_t length);
    void (*set_cursor_color)(Terminal *terminal, const char *color);
    void (*set_cursor_shape)(Terminal *terminal, CursorShape shape);
    /* Waits up to timeout_ms (-1: forever) for an event; returns false on timeout. */
    bool (*read_event)(Terminal *terminal, int timeout_ms, InputEvent *event);
    void (*destroy)(Terminal *terminal);
} TerminalOperations;

/* Common part of every terminal; implementations embed it first. */
struct Terminal
{
    const TerminalOperations *operations;
    /* The Linux console draws its cursor in the cell's color: the cell is redrawn brightly. */
    bool needs_bright_cursor_cell;
    /* The shell for Alt+Z. */
    const char *shell_path;
    /* Waited for together with the input; it gives INPUT_FILES_CHANGED events. NULL for none. Not owned. */
    FileWatcher *watcher;
};

/* Opens the terminal of this platform; NULL (with *error) if standard input is not a terminal. */
Terminal *terminal_open(const char **error);
void terminal_close(Terminal *self);
/* Gives the terminal back its own modes, for another program to use it until terminal_resume. */
void terminal_suspend(Terminal *self, TerminalSuspension suspension);
void terminal_resume(Terminal *self);
TerminalSize terminal_get_size(Terminal *self);
void terminal_write(Terminal *self, const char *text, size_t length);
void terminal_write_text(Terminal *self, const char *text);
void terminal_set_cursor_color(Terminal *self, const char *color);
void terminal_set_cursor_shape(Terminal *self, CursorShape shape);
bool terminal_read_event(Terminal *self, int timeout_ms, InputEvent *event);
void terminal_destroy(Terminal *self);

#endif
