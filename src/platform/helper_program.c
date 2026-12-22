#include "helper_program.h"

#ifdef _WIN32

typedef int helper_program_is_for_posix; /* ISO C does not allow an empty file. */

#else

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "clock.h"

#define POLL_INTERVAL_MS 2
#define MAX_INHERITED_FILES 256

typedef struct Pipe
{
    int read_end;
    int write_end;
} Pipe;

static void close_end(int *end)
{
    if (*end >= 0)
    {
        close(*end);
        *end = -1;
    }
}

static bool open_pipe(Pipe *self)
{
    int ends[2];
    if (pipe(ends) != 0)
    {
        return false;
    }
    self->read_end = ends[0];
    self->write_end = ends[1];
    return true;
}

static void close_pipe(Pipe *self)
{
    close_end(&self->read_end);
    close_end(&self->write_end);
}

/* In the child process: becomes the program, in a session of its own so that it outlives the terminal's window. */
static void become(const char *const arguments[], const Pipe *input, const Pipe *output)
{
    int nothing = open("/dev/null", O_RDWR);
    if (nothing < 0 || dup2(input->read_end, STDIN_FILENO) < 0 ||
        dup2(output->write_end >= 0 ? output->write_end : nothing, STDOUT_FILENO) < 0 || dup2(nothing, STDERR_FILENO) < 0)
    {
        _exit(127);
    }
    for (int file = STDERR_FILENO + 1; file < MAX_INHERITED_FILES; file++)
    {
        close(file);
    }
    setsid();
    signal(SIGPIPE, SIG_DFL);
    execvp(arguments[0], (char *const *)arguments);
    _exit(127);
}

static int remaining(long long deadline)
{
    long long left = deadline - clock_milliseconds();
    return left > 0 ? (int)left : 0;
}

/* Writes the input and reads the output at the same time, until both are done. Returns false if that took too long or failed. */
static bool transfer(Pipe *input, const char *text, size_t length, Pipe *output, StringBuilder *received, long long deadline)
{
    size_t sent = 0;
    for (;;)
    {
        if (sent == length)
        {
            close_end(&input->write_end);
        }
        if (input->write_end < 0 && output->read_end < 0)
        {
            return true;
        }
        struct pollfd files[2] = { { input->write_end, POLLOUT, 0 }, { output->read_end, POLLIN, 0 } };
        int ready = poll(files, 2, remaining(deadline));
        if (ready < 0 && errno == EINTR)
        {
            continue;
        }
        if (ready <= 0)
        {
            return false;
        }
        if (files[0].revents != 0)
        {
            ssize_t count = write(input->write_end, text + sent, length - sent);
            if (count > 0)
            {
                sent += (size_t)count;
            }
            else if (count < 0 && errno != EINTR && errno != EAGAIN)
            {
                return false;
            }
        }
        if (files[1].revents != 0)
        {
            char buffer[4096];
            ssize_t count = read(output->read_end, buffer, sizeof buffer);
            if (count > 0)
            {
                sb_append_n(received, buffer, (size_t)count);
            }
            else if (count == 0)
            {
                close_end(&output->read_end);
            }
            else if (errno != EINTR && errno != EAGAIN)
            {
                return false;
            }
        }
    }
}

/* True if the child ended by itself before the deadline, with exit code 0. Stops it otherwise. */
static bool wait_for(pid_t child, bool is_failed, long long deadline)
{
    int status = 0;
    for (;;)
    {
        pid_t ended = waitpid(child, &status, WNOHANG);
        if (ended == child)
        {
            return !is_failed && WIFEXITED(status) && WEXITSTATUS(status) == 0;
        }
        if (ended < 0 && errno != EINTR)
        {
            return false;
        }
        if (is_failed || remaining(deadline) == 0)
        {
            break;
        }
        clock_sleep(POLL_INTERVAL_MS);
    }
    kill(child, SIGKILL);
    while (waitpid(child, &status, 0) < 0 && errno == EINTR)
    {
    }
    return false;
}

bool helper_program_run(const char *const arguments[], const char *input, size_t length, StringBuilder *output, int timeout_ms)
{
    Pipe to_child = { -1, -1 };
    Pipe from_child = { -1, -1 };
    if (!open_pipe(&to_child) || (output != NULL && !open_pipe(&from_child)))
    {
        close_pipe(&to_child);
        return false;
    }
    pid_t child = fork();
    if (child == 0)
    {
        become(arguments, &to_child, &from_child);
    }
    close_end(&to_child.read_end);
    close_end(&from_child.write_end);
    bool is_successful = false;
    if (child > 0)
    {
        long long deadline = clock_milliseconds() + timeout_ms;
        fcntl(to_child.write_end, F_SETFL, O_NONBLOCK); /* A program that does not read must not stop Blite. */
        struct sigaction ignored = { 0 };
        struct sigaction previous;
        ignored.sa_handler = SIG_IGN;
        sigemptyset(&ignored.sa_mask);
        sigaction(SIGPIPE, &ignored, &previous); /* The program can end before it has read everything. */
        bool is_transferred = transfer(&to_child, input, length, &from_child, output, deadline);
        sigaction(SIGPIPE, &previous, NULL);
        is_successful = wait_for(child, !is_transferred, deadline);
    }
    close_pipe(&to_child);
    close_pipe(&from_child);
    return is_successful;
}

#endif
