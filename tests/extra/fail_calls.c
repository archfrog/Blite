/*
 * For t_system_errors: a library loaded into Blite with LD_PRELOAD that makes one system call fail, as Blite must report every
 * failure. BLITE_FAIL says which:
 *   fsync-folder         fsync of a folder fails with EIO (the flush after a save)
 *   fclose=TEXT          fclose of a file whose path holds TEXT fails with EIO (after the file was read)
 *   tcsetattr=N          the Nth call of tcsetattr fails with EIO (1: raw mode at the start, 2: restoring the terminal)
 * Every other call goes to the C library. Built by the suite: cc -shared -fPIC -o fail_calls.so fail_calls.c -ldl
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

/* The text after "name=" in BLITE_FAIL, "" for a bare "name", or NULL if BLITE_FAIL names another call. */
static const char *wanted(const char *name)
{
    const char *fail = getenv("BLITE_FAIL");
    size_t length = strlen(name);
    if (fail == NULL || strncmp(fail, name, length) != 0)
        return NULL;
    if (fail[length] == '\0')
        return "";
    return fail[length] == '=' ? fail + length + 1 : NULL;
}

/* The C library's own `name`, copied into the function pointer at `function` (ISO C has no cast from dlsym's object pointer). */
static void find_real(const char *name, void *function, size_t size)
{
    void *found = dlsym(RTLD_NEXT, name);
    if (found == NULL || size != sizeof(found))
    {
        fprintf(stderr, "fail_calls: no %s\n", name);
        abort();
    }
    memcpy(function, &found, size);
}

int fsync(int descriptor)
{
    struct stat info;
    if (wanted("fsync-folder") != NULL && fstat(descriptor, &info) == 0 && S_ISDIR(info.st_mode))
    {
        errno = EIO;
        return -1;
    }
    int (*call)(int);
    find_real("fsync", &call, sizeof(call));
    return call(descriptor);
}

int fclose(FILE *file)
{
    const char *text = wanted("fclose");
    bool fails = false;
    if (text != NULL && text[0] != '\0')
    {
        char link[64];
        char path[PATH_MAX];
        snprintf(link, sizeof(link), "/proc/self/fd/%d", fileno(file));
        ssize_t length = readlink(link, path, sizeof(path) - 1);
        if (length > 0)
        {
            path[length] = '\0';
            fails = strstr(path, text) != NULL;
        }
    }
    int (*call)(FILE *);
    find_real("fclose", &call, sizeof(call));
    int result = call(file);
    if (fails)
    {
        errno = EIO;
        return EOF;
    }
    return result;
}

int tcsetattr(int descriptor, int actions, const struct termios *mode)
{
    static int calls = 0;
    const char *number = wanted("tcsetattr");
    if (number != NULL && ++calls == atoi(number))
    {
        errno = EIO;
        return -1;
    }
    int (*call)(int, int, const struct termios *);
    find_real("tcsetattr", &call, sizeof(call));
    return call(descriptor, actions, mode);
}
