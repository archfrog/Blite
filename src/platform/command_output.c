#include "command_output.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#endif

#include "foundation/memory.h"
#include "platform/error_reason.h"
#include "platform/file_system.h"
#include "platform/system_errors.h"
#include "platform/wide_text.h"
#include "platform/windows_path.h"

#ifdef _WIN32
#include "foundation/utf8.h"
#include "process.h"
#endif

#define READ_SIZE 65536

#ifndef _WIN32
#define MAX_INHERITED_FILES 256
#define SYSTEM_SHELL "/bin/sh"

/*
 * The shell that runs a command: the user's own ($SHELL, a full path), so that the command runs as it would at the user's prompt,
 * with the user's settings and aliases (Mikael's choice, over the quicker /bin/sh -c that system() uses); /bin/sh -c without a
 * $SHELL. bash, zsh and the shells like sh read their settings (~/.bashrc) only as an interactive shell, so they get -i, and +m,
 * which turns their job control off again: with it, the command would get a process group and the terminal of its own, Ctrl+Z
 * would stop it, and Blite couldn't see a Ctrl+C. fish and csh read theirs (config.fish, ~/.cshrc) also for -c, and know no +m.
 */
typedef struct CommandShell
{
    const char *path;     /* $SHELL's value, or SYSTEM_SHELL: not owned */
    const char *name;     /* its last part, the new program's argv[0] */
    bool is_interactive;  /* -i +m -c, or -c */
} CommandShell;

static CommandShell command_shell(void)
{
    const char *user_shell = getenv("SHELL");
    CommandShell shell = { SYSTEM_SHELL, "sh", false };
    if (user_shell == NULL || user_shell[0] != '/')
        return shell;
    const char *slash = strrchr(user_shell, '/');
    shell.path = user_shell;
    shell.name = slash[1] != '\0' ? slash + 1 : user_shell;
    shell.is_interactive = strcmp(shell.name, "fish") != 0 && strcmp(shell.name, "csh") != 0 && strcmp(shell.name, "tcsh") != 0;
    return shell;
}

/*
 * Whether an interactive shell's exit status says that its command was stopped by Ctrl+C or Ctrl+\\: bash takes a process group of
 * its own, even with +m, so the signal doesn't reach Blite; it doesn't die of it, as /bin/sh -c does, but exits with 128 and the
 * signal's number. It exits with 1 when Ctrl+C stops a command line of several commands, which can't be told from a failure.
 */
static bool reports_stop(const CommandShell *shell, int exit_status)
{
    return shell->is_interactive && (exit_status == 128 + SIGINT || exit_status == 128 + SIGQUIT);
}

/*
 * The terminal's settings while a command runs, kept to be restored after it. The terminal's suspend key (Ctrl+Z) is turned off
 * then, so that it sends no signal at all: an interactive shell gives the terminal to a process group of its own, and a program it
 * starts while reading its settings (~/.bashrc) would be stopped by Ctrl+Z, and the shell, without job control, would wait for it
 * forever, and Blite too.
 */
typedef struct CommandTerminal
{
    bool is_terminal;         /* standard input is a terminal, whose settings were read */
    struct termios original;  /* as they were before the command */
} CommandTerminal;

/* Turns the terminal's suspend key off for the command; returns what to restore with give_terminal_back. */
static CommandTerminal take_suspend_key(void)
{
    CommandTerminal terminal;
    memset(&terminal, 0, sizeof(terminal));
    if (!isatty(STDIN_FILENO))
        return terminal;
    if (tcgetattr(STDIN_FILENO, &terminal.original) != 0)
    {
        SYSTEM_ERROR("tcgetattr", errno, "the terminal before a command");
        return terminal;
    }
    terminal.is_terminal = true;
    struct termios settings = terminal.original;
    settings.c_cc[VSUSP] = _POSIX_VDISABLE;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) != 0)
        SYSTEM_ERROR("tcsetattr", errno, "the terminal's suspend key before a command");
    return terminal;
}

/*
 * After the command: makes Blite's process group the terminal's foreground one again, should a shell not have given it back
 * (one that was killed), as Blite couldn't read its keys otherwise, and restores the terminal's settings. Keys typed while the
 * command ran that it didn't read are dropped (Mikael's choice): they were meant for the command, or were a Ctrl+Z, which does
 * nothing then, and must not edit the buffer afterwards.
 */
static void give_terminal_back(const CommandTerminal *terminal)
{
    if (!terminal->is_terminal)
        return;
    /* A process group in the background that changes the terminal gets SIGTTOU, which would stop Blite. */
    struct sigaction ignored;
    memset(&ignored, 0, sizeof(ignored));
    ignored.sa_handler = SIG_IGN;
    sigemptyset(&ignored.sa_mask);
    struct sigaction old_output;
    if (sigaction(SIGTTOU, &ignored, &old_output) != 0)
    {
        SYSTEM_ERROR("sigaction", errno, "SIGTTOU after a command");
        return;
    }
    pid_t group = getpgrp();
    pid_t foreground = tcgetpgrp(STDIN_FILENO);
    if (foreground < 0)
        SYSTEM_ERROR("tcgetpgrp", errno, "the terminal after a command");
    else if (foreground != group && tcsetpgrp(STDIN_FILENO, group) != 0)
        SYSTEM_ERROR("tcsetpgrp", errno, "the terminal after a command");
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &terminal->original) != 0)
        SYSTEM_ERROR("tcsetattr", errno, "the terminal after a command");
    if (sigaction(SIGTTOU, &old_output, NULL) != 0)
        SYSTEM_ERROR("sigaction", errno, "SIGTTOU after a command");
}

/* Whether Ctrl+C or Ctrl+\\ came while the command ran: their signals wait, blocked, until the command has ended. */
static bool was_interrupted(void)
{
    sigset_t waiting;
    if (sigpending(&waiting) != 0)
    {
        SYSTEM_ERROR("sigpending", errno, "the signals after a command");
        return false;
    }
    return sigismember(&waiting, SIGINT) == 1 || sigismember(&waiting, SIGQUIT) == 1;
}
#endif

void command_output_init(CommandOutput *self)
{
    sb_init(&self->text);
    self->is_cut = false;
    self->end = COMMAND_NOT_STARTED;
    self->exit_status = 0;
    self->error[0] = '\0';
}

void command_output_free(CommandOutput *self)
{
    sb_free(&self->text);
}

/* Keeps what came, up to COMMAND_OUTPUT_MAX_BYTES. */
static void keep(CommandOutput *self, const char *data, size_t length)
{
    size_t room = COMMAND_OUTPUT_MAX_BYTES - self->text.length;
    if (length > room)
    {
        length = room;
        self->is_cut = true;
    }
    sb_append_n(&self->text, data, length);
}

#ifdef _WIN32

/* "COMSPEC" /d /s /c "command": /s takes the outer quotes away and leaves the command as it is. malloc'd. */
static wchar_t *command_line_of(const char *command)
{
    wchar_t shell[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"COMSPEC", shell, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        wcscpy(shell, L"cmd.exe");
    wchar_t *wide_command = wide_text_from_utf8(command);
    size_t size = wcslen(shell) + wcslen(wide_command) + 32;
    wchar_t *line = mem_alloc(sizeof(wchar_t) * size);
    swprintf(line, size, L"\"%ls\" /d /s /c \"%ls\"", shell, wide_command);
    free(wide_command);
    return line;
}

/* True if the current folder is a network folder (\\server\share), where cmd.exe would run in the Windows folder instead. */
static bool is_network_folder(void)
{
    DWORD size = GetCurrentDirectoryW(0, NULL);
    if (size == 0)
        return false;
    wchar_t *folder = mem_alloc(sizeof(wchar_t) * size);
    DWORD length = GetCurrentDirectoryW(size, folder);
    bool is_network = length >= 2 && length < size && folder[0] == L'\\' && folder[1] == L'\\';
    free(folder);
    return is_network;
}

/* The console's programs write in its code page, unless they write UTF-8. */
static void convert_to_utf8(CommandOutput *self)
{
    UINT code_page = GetConsoleOutputCP();
    if (self->text.length == 0 || code_page == CP_UTF8 || utf8_is_valid(self->text.data, self->text.length))
        return;
    int wide_length = MultiByteToWideChar(code_page, 0, self->text.data, (int)self->text.length, NULL, 0);
    if (wide_length <= 0)
    {
        SYSTEM_ERROR_WINDOWS("MultiByteToWideChar", "the command's output");
        return;
    }
    /* A conversion that fails leaves the text as the command wrote it: shown as Latin-1, but none of it lost. */
    wchar_t *wide_text = mem_alloc(sizeof(wchar_t) * (size_t)wide_length);
    if (MultiByteToWideChar(code_page, 0, self->text.data, (int)self->text.length, wide_text, wide_length) != wide_length)
    {
        SYSTEM_ERROR_WINDOWS("MultiByteToWideChar", "the command's output");
        free(wide_text);
        return;
    }
    int length = WideCharToMultiByte(CP_UTF8, 0, wide_text, wide_length, NULL, 0, NULL, NULL);
    char *utf8 = length > 0 ? mem_alloc((size_t)length) : NULL;
    if (utf8 == NULL || WideCharToMultiByte(CP_UTF8, 0, wide_text, wide_length, utf8, length, NULL, NULL) != length)
    {
        SYSTEM_ERROR_WINDOWS("WideCharToMultiByte", "the command's output");
    }
    else
    {
        sb_clear(&self->text);
        sb_append_n(&self->text, utf8, (size_t)length);
    }
    free(utf8);
    free(wide_text);
}

void command_output_run(CommandOutput *self, const char *command)
{
    if (is_network_folder())
    {
        snprintf(self->error, sizeof(self->error), "cmd.exe cannot run commands in a network folder (\\\\server\\share)");
        return;
    }
    char *current = fs_current_directory();
    bool is_too_long = windows_path_is_too_long_for_current_folder(current);
    free(current);
    if (is_too_long)
    {
        snprintf(self->error, sizeof(self->error), "cmd.exe cannot run commands in a folder of %d characters or more", MAX_PATH);
        return;
    }
    SECURITY_ATTRIBUTES inherited = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
    HANDLE read_end;
    HANDLE write_end;
    if (!CreatePipe(&read_end, &write_end, &inherited, 0))
    {
        snprintf(self->error, sizeof(self->error), "cannot make a pipe: %s", error_reason_of_last_windows_error().text);
        return;
    }
    if (!SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0))
        SYSTEM_ERROR_WINDOWS("SetHandleInformation", "the command's pipe"); /* cmd.exe gets a copy it doesn't use */
    STARTUPINFOW startup;
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = write_end;
    startup.hStdError = write_end;
    PROCESS_INFORMATION process;
    memset(&process, 0, sizeof(process));
    wchar_t *line = command_line_of(command);
    BOOL started = CreateProcessW(NULL, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process);
    DWORD start_error = GetLastError();
    free(line);
    if (!CloseHandle(write_end)) /* Only the command's copy is left, so reading ends when the command does. */
        SYSTEM_ERROR_WINDOWS("CloseHandle", "the command's pipe");
    if (!started)
    {
        if (!CloseHandle(read_end))
            SYSTEM_ERROR_WINDOWS("CloseHandle", "the command's pipe");
        snprintf(self->error, sizeof(self->error), "cannot start cmd.exe: %s", error_reason_of_windows(start_error).text);
        return;
    }
    HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    char *buffer = mem_alloc(READ_SIZE);
    DWORD count;
    bool reported = false; /* once a run, as every later write would fail alike */
    while (ReadFile(read_end, buffer, READ_SIZE, &count, NULL) && count > 0)
    {
        DWORD written;
        if (!WriteFile(console, buffer, count, &written, NULL) && !reported)
        {
            SYSTEM_ERROR_WINDOWS("WriteFile", "the console");
            reported = true;
        }
        keep(self, buffer, count);
    }
    free(buffer);
    if (!CloseHandle(read_end))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "the command's pipe");
    DWORD exit_code = 0;
    bool has_exit_code = false;
    if (WaitForSingleObject(process.hProcess, INFINITE) == WAIT_FAILED)
        SYSTEM_ERROR_WINDOWS("WaitForSingleObject", "cmd.exe");
    else if (!GetExitCodeProcess(process.hProcess, &exit_code))
        SYSTEM_ERROR_WINDOWS("GetExitCodeProcess", "cmd.exe");
    else
        has_exit_code = true;
    if (!CloseHandle(process.hProcess))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "cmd.exe's process");
    if (!CloseHandle(process.hThread))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "cmd.exe's thread");
    /*
     * Keys typed while the command ran that it didn't read are dropped (Mikael's choice), as on Linux: they were meant for the
     * command, or were a Ctrl+Z, which does nothing then, and must not edit the buffer afterwards.
     */
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (input != INVALID_HANDLE_VALUE && input != NULL && GetConsoleMode(input, &mode) && !FlushConsoleInputBuffer(input))
        SYSTEM_ERROR_WINDOWS("FlushConsoleInputBuffer", "the keys typed while a command ran");
    if (!has_exit_code)
    {
        /* Without its exit code, the command's end is unknown: never reported as a success. */
        snprintf(self->error, sizeof(self->error), "cannot tell how cmd.exe ended");
        return;
    }
    self->end = exit_code == (DWORD)0xC000013A ? COMMAND_STOPPED : COMMAND_EXITED; /* STATUS_CONTROL_C_EXIT */
    self->exit_status = (int)exit_code;
    convert_to_utf8(self);
}

#else

/* Shows output as it comes; false (with errno) if the terminal took not all of it. The buffer gets all of it either way. */
static bool write_to_terminal(const char *data, size_t length)
{
    while (length > 0)
    {
        ssize_t written = write(STDOUT_FILENO, data, length);
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0)
        {
            if (written == 0)
                errno = EIO;
            return false;
        }
        data += written;
        length -= (size_t)written;
    }
    return true;
}

/*
 * In the child process: the shell, with the terminal as its input and the pipe as its output. Never returns. Blite's memory is not
 * the child's, so a failure can't be recorded: it ends the child with 127, which the parent reports as the shell's exit status.
 */
static void become_shell(const CommandShell *shell, const char *command, int output)
{
    if (dup2(output, STDOUT_FILENO) < 0 || dup2(output, STDERR_FILENO) < 0)
        _exit(127);
    for (int file = STDERR_FILENO + 1; file < MAX_INHERITED_FILES; file++)
    {
        if (close(file) != 0 && errno != EBADF) /* EBADF: not open, as most of them aren't */
            _exit(127);
    }
    /* Blite ignores these while the command runs; the command gets them as usual. Ctrl+Z stays ignored: see below. */
    if (signal(SIGINT, SIG_DFL) == SIG_ERR || signal(SIGQUIT, SIG_DFL) == SIG_ERR || signal(SIGPIPE, SIG_DFL) == SIG_ERR)
        _exit(127);
    sigset_t none;
    if (sigemptyset(&none) != 0 || sigprocmask(SIG_SETMASK, &none, NULL) != 0)
        _exit(127);
    if (shell->is_interactive)
        execl(shell->path, shell->name, "-i", "+m", "-c", command, (char *)NULL);
    else
        execl(shell->path, shell->name, "-c", command, (char *)NULL);
    fprintf(stderr, "blite: cannot start %s: %s\n", shell->path, error_reason_of_errno(errno).text);
    _exit(127);
}

/* Closes both ends of a pipe that was not used. */
static void close_pipe(const int ends[2])
{
    for (int i = 0; i < 2; i++)
    {
        if (close(ends[i]) != 0)
            SYSTEM_ERROR("close", errno, "the command's pipe");
    }
}

void command_output_run(CommandOutput *self, const char *command)
{
    int ends[2];
    if (pipe(ends) != 0)
    {
        snprintf(self->error, sizeof(self->error), "cannot make a pipe: %s", error_reason_of_errno(errno).text);
        return;
    }
    /*
     * The shell starts in Blite's process group, so the keys that send signals reach both: Ctrl+C and Ctrl+\ must stop only the
     * command, and Ctrl+Z, which would stop Blite too, while it waits for the command, does nothing. An interactive shell ($SHELL
     * -ic) puts the command in a process group of its own, which has the terminal while it runs; the terminal's suspend key is off
     * meanwhile (take_suspend_key), so that Ctrl+Z can't stop what that group runs either.
     */
    struct sigaction ignored;
    memset(&ignored, 0, sizeof(ignored));
    ignored.sa_handler = SIG_IGN;
    sigemptyset(&ignored.sa_mask);
    struct sigaction old_interrupt;
    struct sigaction old_quit;
    struct sigaction old_stop;
    if (sigaction(SIGINT, &ignored, &old_interrupt) != 0 || sigaction(SIGQUIT, &ignored, &old_quit) != 0 ||
        sigaction(SIGTSTP, &ignored, &old_stop) != 0)
    {
        /* Only with a bad signal number, so not here: then the old handlers are unknown, and nothing is changed back. */
        int code = errno;
        SYSTEM_ERROR("sigaction", code, "the signals while a command runs");
        close_pipe(ends);
        snprintf(self->error, sizeof(self->error), "cannot run the command: %s", error_reason_of_errno(code).text);
        return;
    }
    CommandShell shell = command_shell();
    /* Blocked, so that they wait instead of being ignored, and tell afterwards that Ctrl+C or Ctrl+\\ was pressed. */
    sigset_t interrupts;
    sigset_t old_mask;
    bool blocked = sigemptyset(&interrupts) == 0 && sigaddset(&interrupts, SIGINT) == 0 && sigaddset(&interrupts, SIGQUIT) == 0 &&
                   sigprocmask(SIG_BLOCK, &interrupts, &old_mask) == 0;
    if (!blocked)
        SYSTEM_ERROR("sigprocmask", errno, "the signals while a command runs");
    CommandTerminal terminal = take_suspend_key();
    pid_t child = fork();
    if (child == 0)
    {
        if (close(ends[0]) != 0)
            _exit(127);
        become_shell(&shell, command, ends[1]);
    }
    if (close(ends[1]) != 0)
        SYSTEM_ERROR("close", errno, "the command's pipe");
    if (child < 0)
    {
        snprintf(self->error, sizeof(self->error), "cannot start %s: %s", shell.path, error_reason_of_errno(errno).text);
    }
    else
    {
        char *buffer = mem_alloc(READ_SIZE);
        bool reported = false; /* once a run, as every later write would fail alike */
        for (;;)
        {
            ssize_t count = read(ends[0], buffer, READ_SIZE);
            if (count < 0 && errno == EINTR)
                continue;
            if (count <= 0)
                break;
            if (!write_to_terminal(buffer, (size_t)count) && !reported)
            {
                SYSTEM_ERROR("write", errno, "the terminal");
                reported = true;
            }
            keep(self, buffer, (size_t)count);
        }
        free(buffer);
        int status = 0;
        pid_t ended;
        while ((ended = waitpid(child, &status, 0)) < 0 && errno == EINTR)
        {
        }
        if (ended < 0)
        {
            /* Without its status, the command's end is unknown: never reported as a success. */
            int code = errno;
            SYSTEM_ERROR("waitpid", code, shell.path);
            snprintf(self->error, sizeof(self->error), "cannot tell how %s ended: %s", shell.path,
                     error_reason_of_errno(code).text);
        }
        else
        {
            self->end = WIFSIGNALED(status) ? COMMAND_STOPPED : COMMAND_EXITED;
            self->exit_status = WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status);
            if (self->end == COMMAND_EXITED && (was_interrupted() || reports_stop(&shell, self->exit_status)))
                self->end = COMMAND_STOPPED;
        }
    }
    give_terminal_back(&terminal);
    if (close(ends[0]) != 0)
        SYSTEM_ERROR("close", errno, "the command's pipe");
    /* A signal that waits is ignored when it is let through, as the handlers are still SIG_IGN. */
    if (blocked && sigprocmask(SIG_SETMASK, &old_mask, NULL) != 0)
        SYSTEM_ERROR("sigprocmask", errno, "the signals after a command");
    if (sigaction(SIGINT, &old_interrupt, NULL) != 0 || sigaction(SIGQUIT, &old_quit, NULL) != 0 ||
        sigaction(SIGTSTP, &old_stop, NULL) != 0)
        SYSTEM_ERROR("sigaction", errno, "the signals after a command");
}

#endif
