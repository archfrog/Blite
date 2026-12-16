#include "process.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <stdlib.h>
#include <windows.h>
#else
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

int process_run_shell(const char *shell, char *error, size_t error_size)
{
#ifdef _WIN32
    int length = MultiByteToWideChar(CP_UTF8, 0, shell, -1, NULL, 0);
    wchar_t *command = malloc(sizeof(wchar_t) * (size_t)(length > 0 ? length : 1));
    if (command == NULL)
    {
        snprintf(error, error_size, "out of memory");
        return -1;
    }
    MultiByteToWideChar(CP_UTF8, 0, shell, -1, command, length);
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    memset(&process, 0, sizeof(process));
    BOOL started = CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process);
    free(command);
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
