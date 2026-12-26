/*
 * For t_system_errors: a library loaded into Blite with LD_PRELOAD that makes one system call fail, as Blite must report every
 * failure. BLITE_FAIL says which:
 *   fsync-folder         fsync of a folder fails with EIO (the flush after a save)
 *   fclose=TEXT          fclose of a file whose path holds TEXT fails with EIO (after the file was read)
 *   tcsetattr=N          the Nth call of tcsetattr fails with EIO (1: raw mode at the start, 2: restoring the terminal)
 *   write=TEXT           write to a file whose path holds TEXT fails with ENOSPC (a full disk)
 *   close=TEXT           close of a file whose path holds TEXT fails with EIO (after the file was closed)
 *   rename=TEXT          rename of a file whose path holds TEXT fails with EIO
 *   unlink=TEXT          unlink of a file whose path holds TEXT fails with EACCES
 *   fchmod               every fchmod fails with EPERM
 *   pipe, fork           every pipe fails with EMFILE, every fork with EAGAIN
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
#include <sys/types.h>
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

/* True if BLITE_FAIL names `name` with a text that the path of the open file `descriptor` holds. */
static bool fails_for_descriptor(const char *name, int descriptor)
{
    const char *text = wanted(name);
    if (text == NULL || text[0] == '\0')
        return false;
    char link[64];
    char path[PATH_MAX];
    snprintf(link, sizeof(link), "/proc/self/fd/%d", descriptor);
    ssize_t length = readlink(link, path, sizeof(path) - 1);
    if (length <= 0)
        return false;
    path[length] = '\0';
    return strstr(path, text) != NULL;
}

/* True if BLITE_FAIL names `name` with a text that `path` holds. */
static bool fails_for_path(const char *name, const char *path)
{
    const char *text = wanted(name);
    return text != NULL && text[0] != '\0' && strstr(path, text) != NULL;
}

ssize_t write(int descriptor, const void *data, size_t size)
{
    if (fails_for_descriptor("write", descriptor))
    {
        errno = ENOSPC;
        return -1;
    }
    ssize_t (*call)(int, const void *, size_t);
    find_real("write", &call, sizeof(call));
    return call(descriptor, data, size);
}

int close(int descriptor)
{
    bool fails = fails_for_descriptor("close", descriptor); /* before closing, while the path can still be found */
    int (*call)(int);
    find_real("close", &call, sizeof(call));
    int result = call(descriptor);
    if (fails)
    {
        errno = EIO;
        return -1;
    }
    return result;
}

int rename(const char *from, const char *to)
{
    if (fails_for_path("rename", from))
    {
        errno = EIO;
        return -1;
    }
    int (*call)(const char *, const char *);
    find_real("rename", &call, sizeof(call));
    return call(from, to);
}

int unlink(const char *path)
{
    if (fails_for_path("unlink", path))
    {
        errno = EACCES;
        return -1;
    }
    int (*call)(const char *);
    find_real("unlink", &call, sizeof(call));
    return call(path);
}

int fchmod(int descriptor, mode_t mode)
{
    if (wanted("fchmod") != NULL)
    {
        errno = EPERM;
        return -1;
    }
    int (*call)(int, mode_t);
    find_real("fchmod", &call, sizeof(call));
    return call(descriptor, mode);
}

int pipe(int ends[2])
{
    if (wanted("pipe") != NULL)
    {
        errno = EMFILE;
        return -1;
    }
    int (*call)(int[2]);
    find_real("pipe", &call, sizeof(call));
    return call(ends);
}

pid_t fork(void)
{
    if (wanted("fork") != NULL)
    {
        errno = EAGAIN;
        return -1;
    }
    pid_t (*call)(void);
    find_real("fork", &call, sizeof(call));
    return call();
}
