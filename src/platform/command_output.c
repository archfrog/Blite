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
#include <unistd.h>
#endif

#include "foundation/memory.h"
#include "platform/system_errors.h"

#ifdef _WIN32
#include "foundation/utf8.h"
#include "process.h"
#endif

#define READ_SIZE 65536

#ifndef _WIN32
#define MAX_INHERITED_FILES 256
#define SHELL_PATH "/bin/sh"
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

/* UTF-8 to UTF-16; malloc'd. */
static wchar_t *wide(const char *text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *result = mem_zalloc(sizeof(wchar_t) * (size_t)(length > 0 ? length : 1));
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result, length);
    return result;
}

/* "COMSPEC" /d /s /c "command": /s takes the outer quotes away and leaves the command as it is. malloc'd. */
static wchar_t *command_line_of(const char *command)
{
    wchar_t shell[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"COMSPEC", shell, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        wcscpy(shell, L"cmd.exe");
    wchar_t *wide_command = wide(command);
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
        return;
    wchar_t *wide_text = mem_alloc(sizeof(wchar_t) * (size_t)wide_length);
    MultiByteToWideChar(code_page, 0, self->text.data, (int)self->text.length, wide_text, wide_length);
    int length = WideCharToMultiByte(CP_UTF8, 0, wide_text, wide_length, NULL, 0, NULL, NULL);
    if (length > 0)
    {
        char *utf8 = mem_alloc((size_t)length);
        WideCharToMultiByte(CP_UTF8, 0, wide_text, wide_length, utf8, length, NULL, NULL);
        sb_clear(&self->text);
        sb_append_n(&self->text, utf8, (size_t)length);
        free(utf8);
    }
    free(wide_text);
}

void command_output_run(CommandOutput *self, const char *command)
{
    if (is_network_folder())
    {
        snprintf(self->error, sizeof(self->error), "cmd.exe cannot run commands in a network folder (\\\\server\\share)");
        return;
    }
    SECURITY_ATTRIBUTES inherited = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
    HANDLE read_end;
    HANDLE write_end;
    if (!CreatePipe(&read_end, &write_end, &inherited, 0))
    {
        snprintf(self->error, sizeof(self->error), "cannot make a pipe (error %lu)", (unsigned long)GetLastError());
        return;
    }
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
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
    process_leave_interrupts_to_child(true);
    BOOL started = CreateProcessW(NULL, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process);
    DWORD start_error = GetLastError();
    free(line);
    CloseHandle(write_end); /* Only the command's copy is left, so reading ends when the command does. */
    if (!started)
    {
        process_leave_interrupts_to_child(false);
        CloseHandle(read_end);
        snprintf(self->error, sizeof(self->error), "cannot start cmd.exe (error %lu)", (unsigned long)start_error);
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
    CloseHandle(read_end);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exit_code = 0;
    GetExitCodeProcess(process.hProcess, &exit_code);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    process_leave_interrupts_to_child(false);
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

/* In the child process: the shell, with the terminal as its input and the pipe as its output. Never returns. */
static void become_shell(const char *command, int output)
{
    if (dup2(output, STDOUT_FILENO) < 0 || dup2(output, STDERR_FILENO) < 0)
        _exit(127);
    for (int file = STDERR_FILENO + 1; file < MAX_INHERITED_FILES; file++)
        close(file);
    /* Blite ignores these while the command runs; the command gets them as usual. Ctrl+Z stays ignored: see below. */
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGPIPE, SIG_DFL);
    sigset_t none;
    sigemptyset(&none);
    sigprocmask(SIG_SETMASK, &none, NULL);
    execl(SHELL_PATH, "sh", "-c", command, (char *)NULL);
    fprintf(stderr, "blite: cannot start %s: %s\n", SHELL_PATH, strerror(errno));
    _exit(127);
}

void command_output_run(CommandOutput *self, const char *command)
{
    int ends[2];
    if (pipe(ends) != 0)
    {
        snprintf(self->error, sizeof(self->error), "cannot make a pipe: %s", strerror(errno));
        return;
    }
    /*
     * The command is in Blite's process group, so the keys that send signals reach both: Ctrl+C and Ctrl+\ must stop only the
     * command, and Ctrl+Z, which would stop Blite too, while it waits for the command, does nothing.
     */
    struct sigaction ignored;
    memset(&ignored, 0, sizeof(ignored));
    ignored.sa_handler = SIG_IGN;
    sigemptyset(&ignored.sa_mask);
    struct sigaction old_interrupt;
    struct sigaction old_quit;
    struct sigaction old_stop;
    sigaction(SIGINT, &ignored, &old_interrupt);
    sigaction(SIGQUIT, &ignored, &old_quit);
    sigaction(SIGTSTP, &ignored, &old_stop);
    pid_t child = fork();
    if (child == 0)
    {
        close(ends[0]);
        become_shell(command, ends[1]);
    }
    close(ends[1]);
    if (child < 0)
    {
        snprintf(self->error, sizeof(self->error), "cannot start %s: %s", SHELL_PATH, strerror(errno));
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
        while (waitpid(child, &status, 0) < 0 && errno == EINTR)
        {
        }
        self->end = WIFSIGNALED(status) ? COMMAND_STOPPED : COMMAND_EXITED;
        self->exit_status = WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status);
    }
    close(ends[0]);
    sigaction(SIGINT, &old_interrupt, NULL);
    sigaction(SIGQUIT, &old_quit, NULL);
    sigaction(SIGTSTP, &old_stop, NULL);
}

#endif
