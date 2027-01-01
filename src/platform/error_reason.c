#include "error_reason.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* The errno codes that not every C library has (the Windows one lacks EDQUOT, older ones ETXTBSY and ELOOP); 0 is no code. */
#ifdef EDQUOT
#define CODE_EDQUOT EDQUOT
#else
#define CODE_EDQUOT 0
#endif
#ifdef ETXTBSY
#define CODE_ETXTBSY ETXTBSY
#else
#define CODE_ETXTBSY 0
#endif
#ifdef ELOOP
#define CODE_ELOOP ELOOP
#else
#define CODE_ELOOP 0
#endif

#define ERRNO_CODES_MAX 2
#define WINDOWS_CODES_MAX 3

/* One reason and the codes that mean it on each system; 0 is no code. The Windows codes are numbers: no header is needed. */
typedef struct KnownReason
{
    const char *text;
    int errno_codes[ERRNO_CODES_MAX];
    unsigned long windows_codes[WINDOWS_CODES_MAX];
} KnownReason;

static const KnownReason known_reasons[] =
{
    /* ERROR_ACCESS_DENIED */
    { "Permission denied", { EACCES, 0 }, { 5, 0, 0 } },
    /* ERROR_PRIVILEGE_NOT_HELD */
    { "Operation not permitted", { EPERM, 0 }, { 1314, 0, 0 } },
    /* ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND, ERROR_INVALID_DRIVE */
    { "No such file or directory", { ENOENT, 0 }, { 2, 3, 15 } },
    /* ERROR_DISK_FULL, ERROR_HANDLE_DISK_FULL */
    { "No space left on device", { ENOSPC, 0 }, { 112, 39, 0 } },
    /* ERROR_DISK_QUOTA_EXCEEDED */
    { "Disk quota exceeded", { CODE_EDQUOT, 0 }, { 1295, 0, 0 } },
    /* ERROR_SHARING_VIOLATION, ERROR_LOCK_VIOLATION; ETXTBSY is a program that runs (glibc: "Text file busy") */
    { "File in use by another program", { CODE_ETXTBSY, 0 }, { 32, 33, 0 } },
    /* ERROR_WRITE_PROTECT */
    { "Read-only file system", { EROFS, 0 }, { 19, 0, 0 } },
    /* ERROR_FILENAME_EXCED_RANGE */
    { "File name too long", { ENAMETOOLONG, 0 }, { 206, 0, 0 } },
    { "Is a directory", { EISDIR, 0 }, { 0, 0, 0 } },
    /* ERROR_DIRECTORY */
    { "Not a directory", { ENOTDIR, 0 }, { 267, 0, 0 } },
    /* ERROR_FILE_EXISTS, ERROR_ALREADY_EXISTS */
    { "File exists", { EEXIST, 0 }, { 80, 183, 0 } },
    /* ERROR_DIR_NOT_EMPTY */
    { "Directory not empty", { ENOTEMPTY, 0 }, { 145, 0, 0 } },
    /* ERROR_IO_DEVICE, ERROR_CRC */
    { "Input/output error", { EIO, 0 }, { 1117, 23, 0 } },
    /* ERROR_INVALID_PARAMETER */
    { "Invalid argument", { EINVAL, 0 }, { 87, 0, 0 } },
    /* ERROR_NOT_ENOUGH_MEMORY, ERROR_OUTOFMEMORY */
    { "Cannot allocate memory", { ENOMEM, 0 }, { 8, 14, 0 } },
    /* ERROR_TOO_MANY_OPEN_FILES */
    { "Too many open files", { EMFILE, ENFILE }, { 4, 0, 0 } },
    /* ERROR_NOT_SAME_DEVICE */
    { "Invalid cross-device link", { EXDEV, 0 }, { 17, 0, 0 } },
    /* ERROR_BROKEN_PIPE, ERROR_NO_DATA */
    { "Broken pipe", { EPIPE, 0 }, { 109, 232, 0 } },
    /* ERROR_BAD_EXE_FORMAT */
    { "Exec format error", { ENOEXEC, 0 }, { 193, 0, 0 } },
    /* ERROR_CANT_RESOLVE_FILENAME */
    { "Too many levels of symbolic links", { CODE_ELOOP, 0 }, { 1921, 0, 0 } },
    /* Windows' own: ERROR_INVALID_NAME, ERROR_BAD_PATHNAME */
    { "Invalid file name", { 0, 0 }, { 123, 161, 0 } },
    /* ERROR_BAD_NETPATH, ERROR_BAD_NET_NAME */
    { "Network path not found", { 0, 0 }, { 53, 67, 0 } },
    /* ERROR_NETNAME_DELETED */
    { "Network name no longer available", { 0, 0 }, { 64, 0, 0 } },
    /* ERROR_NOT_READY */
    { "Device not ready", { 0, 0 }, { 21, 0, 0 } },
};

#define KNOWN_REASON_COUNT ((int)(sizeof(known_reasons) / sizeof(known_reasons[0])))

static ErrorReason reason_of_text(const char *text)
{
    ErrorReason reason;
    snprintf(reason.text, sizeof(reason.text), "%s", text);
    return reason;
}

ErrorReason error_reason_of_errno(int code)
{
    for (int i = 0; i < KNOWN_REASON_COUNT; i++)
    {
        for (int j = 0; j < ERRNO_CODES_MAX; j++)
        {
            if (code != 0 && known_reasons[i].errno_codes[j] == code)
                return reason_of_text(known_reasons[i].text);
        }
    }
    const char *text = strerror(code);
    return reason_of_text(text != NULL && text[0] != '\0' ? text : "Unknown error");
}

ErrorReason error_reason_of_windows(unsigned long code)
{
    for (int i = 0; i < KNOWN_REASON_COUNT; i++)
    {
        for (int j = 0; j < WINDOWS_CODES_MAX; j++)
        {
            if (code != 0 && known_reasons[i].windows_codes[j] == code)
                return reason_of_text(known_reasons[i].text);
        }
    }
    ErrorReason reason;
#ifdef _WIN32
    char text[ERROR_REASON_SIZE - 24]; /* room for " (error 4294967295)" */
    DWORD length = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, (DWORD)code,
                                  MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), text, sizeof(text), NULL);
    while (length > 0 && strchr("\r\n. ", text[length - 1]) != NULL)
        length--;
    /* Without US English texts installed, FormatMessageA fails rather than give another language's: then the number alone. */
    if (length > 0)
    {
        snprintf(reason.text, sizeof(reason.text), "%.*s (error %lu)", (int)length, text, code);
        return reason;
    }
#endif
    snprintf(reason.text, sizeof(reason.text), "error %lu", code);
    return reason;
}

#ifdef _WIN32
ErrorReason error_reason_of_last_windows_error(void)
{
    return error_reason_of_windows((unsigned long)GetLastError());
}
#endif
