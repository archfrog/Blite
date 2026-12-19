#include "process.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#ifdef _WIN32
#include "foundation/memory.h"
#endif

#ifdef _WIN32

/* UTF-8 to UTF-16; malloc'd. */
static wchar_t *wide(const char *text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *result = mem_zalloc(sizeof(wchar_t) * (size_t)(length > 0 ? length : 1));
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result, length);
    return result;
}

#else

/* In the child process: goes to the folder, if possible. PWD tells the shell the path by its own name, also through a link. */
static void enter_folder(const char *folder)
{
    if (chdir(folder) == 0)
    {
        setenv("PWD", folder, 1);
        return;
    }
    fprintf(stderr, "blite: cannot go to %s: %s\n", folder, strerror(errno));
}

#endif

int process_run_shell(const char *shell, const char *folder, char *error, size_t error_size)
{
#ifdef _WIN32
    wchar_t *command = wide(shell);
    /* CMD.EXE cannot start in a network folder (\\server\share) and would go to the Windows folder instead. */
    wchar_t *start_folder = folder != NULL && strncmp(folder, "\\\\", 2) != 0 ? wide(folder) : NULL;
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    memset(&process, 0, sizeof(process));
    BOOL started = CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, start_folder, &startup, &process);
    if (!started && start_folder != NULL)
    {
        started = CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process);
    }
    free(command);
    free(start_folder);
    if (!started)
    {
        snprintf(error, error_size, "cannot start %s (error %lu)", shell, (unsigned long)GetLastError());
        return -1;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    return 0;
#else
    pid_t child = fork();
    if (child < 0)
    {
        snprintf(error, error_size, "%s", strerror(errno));
        return -1;
    }
    if (child == 0)
    {
        if (folder != NULL)
        {
            enter_folder(folder);
        }
        execl(shell, shell, (char *)NULL);
        fprintf(stderr, "blite: cannot start %s: %s\n", shell, strerror(errno));
        _exit(127);
    }
    int status;
    while (waitpid(child, &status, 0) < 0)
    {
        if (errno != EINTR)
        {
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
