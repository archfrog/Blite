#include "process.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#else
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "platform/error_reason.h"
#include "platform/system_errors.h"
#include "platform/wide_text.h"
#include "platform/windows_path.h"

#ifdef _WIN32
#include "foundation/memory.h"
#endif

#ifdef _WIN32

/* The command line that starts a program without arguments: in quotes, as its path may have spaces in it. */
static wchar_t *command_line_of(const char *program)
{
    size_t size = strlen(program) + 3;
    char *quoted = mem_alloc(size);
    snprintf(quoted, size, "\"%s\"", program);
    wchar_t *result = wide_text_from_utf8(quoted);
    free(quoted);
    return result;
}

/* The parent's id, or 0 if it is not known. */
static DWORD parent_of(HANDLE snapshot, DWORD process)
{
    PROCESSENTRY32W entry;
    memset(&entry, 0, sizeof(entry));
    entry.dwSize = sizeof(entry);
    for (BOOL found = Process32FirstW(snapshot, &entry); found; found = Process32NextW(snapshot, &entry))
    {
        if (entry.th32ProcessID == process)
            return entry.th32ParentProcessID;
    }
    return 0;
}

static bool start_time_of(HANDLE process, ULARGE_INTEGER *time)
{
    FILETIME created;
    FILETIME exited;
    FILETIME kernel;
    FILETIME user;
    if (!GetProcessTimes(process, &created, &exited, &kernel, &user))
        return false;
    time->LowPart = created.dwLowDateTime;
    time->HighPart = created.dwHighDateTime;
    return true;
}

static bool is_shell(const wchar_t *path)
{
    static const wchar_t *const shells[] = { L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"bash.exe", L"nu.exe" };
    const wchar_t *separator = wcsrchr(path, L'\\');
    const wchar_t *name = separator != NULL ? separator + 1 : path;
    for (size_t i = 0; i < sizeof shells / sizeof shells[0]; i++)
    {
        if (_wcsicmp(name, shells[i]) == 0)
            return true;
    }
    return false;
}

/* The name of `shell` (UTF-8, a path or a name) without its folder: "pwsh.exe"; points into `shell`. */
static const char *program_name(const char *shell)
{
    const char *name = shell;
    for (const char *c = shell; *c != '\0'; c++)
    {
        if (*c == '\\' || *c == '/')
            name = c + 1;
    }
    return name;
}

/*
 * The path of `process` if it is a shell (malloc'd), or NULL. *started is when the process below it started, and becomes when
 * this one did; if that is later, it is another program that got the id of a parent that has ended, and *is_parent becomes 0.
 */
static char *shell_path_of(DWORD process, ULARGE_INTEGER *started, bool *is_parent)
{
    *is_parent = false;
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
    if (handle == NULL)
        return NULL;
    char *result = NULL;
    ULARGE_INTEGER time;
    if (start_time_of(handle, &time) && time.QuadPart <= started->QuadPart)
    {
        *is_parent = true;
        *started = time;
        wchar_t path[MAX_PATH * 4];
        DWORD length = sizeof path / sizeof path[0];
        if (QueryFullProcessImageNameW(handle, 0, path, &length) && is_shell(path))
            result = wide_text_to_utf8(path);
    }
    if (!CloseHandle(handle))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "a parent process");
    return result;
}

char *process_user_shell(void)
{
    enum { MAX_PARENTS = 16 };
    char *result = NULL;
    ULARGE_INTEGER started;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE)
    {
        DWORD process = GetCurrentProcessId();
        bool is_parent = start_time_of(GetCurrentProcess(), &started);
        for (int i = 0; i < MAX_PARENTS && is_parent && result == NULL; i++)
        {
            process = parent_of(snapshot, process);
            if (process == 0)
                break;
            result = shell_path_of(process, &started, &is_parent);
        }
        if (!CloseHandle(snapshot))
            SYSTEM_ERROR_WINDOWS("CloseHandle", "the list of processes");
    }
    if (result == NULL)
    {
        const wchar_t *shell = _wgetenv(L"COMSPEC");
        result = wide_text_to_utf8(shell != NULL && shell[0] != L'\0' ? shell : L"cmd.exe");
    }
    return result;
}

#else

/*
 * In the child process: goes to the folder, if possible. PWD tells the shell the path by its own name, also through a link. The
 * child's failures can't be recorded in Blite's memory, so they are written in the terminal, which the shell has then.
 */
static void enter_folder(const char *folder)
{
    if (chdir(folder) != 0)
        fprintf(stderr, "blite: cannot go to %s: %s\n", folder, error_reason_of_errno(errno).text);
    else if (setenv("PWD", folder, 1) != 0)
        fprintf(stderr, "blite: cannot set PWD to %s: %s\n", folder, error_reason_of_errno(errno).text);
}

#endif

int process_run_shell(const char *shell, const char *folder, char *error, size_t error_size)
{
#ifdef _WIN32
    if (folder != NULL && windows_path_is_too_long_for_current_folder(folder))
    {
        /*
         * Windows starts no program in such a folder, not even a long-path-aware one (PowerShell 7 was tried): the shell would
         * start in Blite's own folder instead, without a word.
         */
        snprintf(error, error_size, "%s cannot start in a folder of %d characters or more", program_name(shell), MAX_PATH);
        return -1;
    }
    wchar_t *command = command_line_of(shell);
    /* CMD.EXE cannot start in a network folder (\\server\share) and would go to the Windows folder instead. */
    wchar_t *start_folder = folder != NULL && strncmp(folder, "\\\\", 2) != 0 ? wide_text_from_utf8(folder) : NULL;
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    memset(&process, 0, sizeof(process));
    BOOL started = CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, start_folder, &startup, &process);
    if (!started && start_folder != NULL)
        started = CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process);
    free(command);
    free(start_folder);
    if (!started)
    {
        snprintf(error, error_size, "cannot start %s: %s", shell, error_reason_of_last_windows_error().text);
        return -1;
    }
    if (WaitForSingleObject(process.hProcess, INFINITE) == WAIT_FAILED)
        SYSTEM_ERROR_WINDOWS("WaitForSingleObject", shell);
    if (!CloseHandle(process.hProcess))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "the shell's process");
    if (!CloseHandle(process.hThread))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "the shell's thread");
    return 0;
#else
    pid_t child = fork();
    if (child < 0)
    {
        snprintf(error, error_size, "%s", error_reason_of_errno(errno).text);
        return -1;
    }
    if (child == 0)
    {
        if (folder != NULL)
            enter_folder(folder);
        execl(shell, shell, (char *)NULL);
        fprintf(stderr, "blite: cannot start %s: %s\n", shell, error_reason_of_errno(errno).text);
        _exit(127);
    }
    int status;
    while (waitpid(child, &status, 0) < 0)
    {
        if (errno != EINTR)
        {
            SYSTEM_ERROR("waitpid", errno, shell);
            break;
        }
    }
    return 0;
#endif
}

unsigned long process_id(void)
{
#ifdef _WIN32
    return (unsigned long)GetCurrentProcessId();
#else
    return (unsigned long)getpid();
#endif
}

bool process_is_running(unsigned long id)
{
#ifdef _WIN32
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)id);
    if (process == NULL)
        return GetLastError() == ERROR_ACCESS_DENIED; /* It exists, but belongs to somebody else. */
    DWORD state = WaitForSingleObject(process, 0);
    if (state == WAIT_FAILED)
        SYSTEM_ERROR_WINDOWS("WaitForSingleObject", "a Blite that wrote recovery files");
    /* Unknown counts as running, so that another Blite's recovery files are never taken from it. */
    bool running = state != WAIT_OBJECT_0;
    if (!CloseHandle(process))
        SYSTEM_ERROR_WINDOWS("CloseHandle", "a Blite that wrote recovery files");
    return running;
#else
    if (id == 0 || id > (unsigned long)0x7fffffff)
        return false; /* 0 would ask about the process group, and a pid_t can't be larger */
    return kill((pid_t)id, 0) == 0 || errno == EPERM;
#endif
}
