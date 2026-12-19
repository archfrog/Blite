#include "file_system.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static char last_error[256] = "";

static void remember_error(int code)
{
    snprintf(last_error, sizeof(last_error), "%s", strerror(code));
}

const char *fs_last_error(void)
{
    return last_error;
}

char fs_separator(void)
{
#ifdef _WIN32
    return '\\';
#else
    return '/';
#endif
}

int fs_is_separator(char c)
{
#ifdef _WIN32
    return c == '\\' || c == '/';
#else
    return c == '/';
#endif
}

int fs_ignores_case(void)
{
#ifdef _WIN32
    return 1;
#else
    return 0;
#endif
}

#ifdef _WIN32

/* UTF-8 to a malloc'd UTF-16 string. */
static wchar_t *wide(const char *text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *result = mem_alloc(sizeof(wchar_t) * (size_t)(length > 0 ? length : 1));
    if (length <= 0)
    {
        result[0] = 0;
        return result;
    }
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result, length);
    return result;
}

/* UTF-16 to a malloc'd UTF-8 string. */
static char *narrow(const wchar_t *text)
{
    int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    char *result = mem_alloc((size_t)(length > 0 ? length : 1));
    if (length <= 0)
    {
        result[0] = 0;
        return result;
    }
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result, length, NULL, NULL);
    return result;
}

static FILE *open_file(const char *path, const char *mode)
{
    wchar_t *wide_path = wide(path);
    wchar_t *wide_mode = wide(mode);
    FILE *file = _wfopen(wide_path, wide_mode);
    free(wide_path);
    free(wide_mode);
    return file;
}

int fs_file_exists(const char *path)
{
    wchar_t *wide_path = wide(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

int fs_is_read_only(const char *path)
{
    wchar_t *wide_path = wide(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0;
}

int fs_directory_exists(const char *path)
{
    wchar_t *wide_path = wide(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

FileStamp fs_file_stamp(const char *path)
{
    FileStamp stamp = { 0, 0, 0 };
    WIN32_FILE_ATTRIBUTE_DATA data;
    wchar_t *wide_path = wide(path);
    BOOL found = GetFileAttributesExW(wide_path, GetFileExInfoStandard, &data);
    free(wide_path);
    if (found && (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
    {
        stamp.exists = 1;
        stamp.modified = ((long long)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
        stamp.size = ((long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    }
    return stamp;
}

int fs_copy_file(const char *from, const char *to)
{
    wchar_t *wide_from = wide(from);
    wchar_t *wide_to = wide(to);
    BOOL ok = CopyFileW(wide_from, wide_to, FALSE);
    free(wide_from);
    free(wide_to);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "cannot copy (error %lu)", (unsigned long)GetLastError());
        return -1;
    }
    return 0;
}

char *fs_full_path(const char *path)
{
    wchar_t *wide_path = wide(path);
    wchar_t buffer[32768];
    DWORD length = GetFullPathNameW(wide_path, 32768, buffer, NULL);
    free(wide_path);
    if (length == 0 || length >= 32768)
    {
        return mem_strdup(path);
    }
    return narrow(buffer);
}

char *fs_current_directory(void)
{
    wchar_t buffer[32768];
    DWORD length = GetCurrentDirectoryW(32768, buffer);
    if (length == 0 || length >= 32768)
    {
        return mem_strdup(".");
    }
    return narrow(buffer);
}

char *fs_executable_directory(void)
{
    wchar_t buffer[32768];
    DWORD length = GetModuleFileNameW(NULL, buffer, 32768);
    if (length == 0 || length >= 32768)
    {
        return mem_strdup(".");
    }
    char *path = narrow(buffer);
    char *folder = fs_directory_name(path);
    free(path);
    return folder;
}

int fs_list_directory(const char *path, int folders, StringList *names)
{
    char *pattern = fs_join(path, "*");
    wchar_t *wide_pattern = wide(pattern);
    free(pattern);
    WIN32_FIND_DATAW data;
    HANDLE handle = FindFirstFileW(wide_pattern, &data);
    free(wide_pattern);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    do
    {
        if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
        {
            continue;
        }
        int is_folder = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (is_folder == (folders != 0))
        {
            strlist_add_owned(names, narrow(data.cFileName));
        }
    }
    while (FindNextFileW(handle, &data));
    FindClose(handle);
    return 1;
}

int fs_is_rooted(const char *path)
{
    if (fs_is_separator(path[0]))
    {
        return 1;
    }
    return path[0] != '\0' && path[1] == ':';
}

#else

static FILE *open_file(const char *path, const char *mode)
{
    return fopen(path, mode);
}

int fs_file_exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && !S_ISDIR(info.st_mode);
}

int fs_is_read_only(const char *path)
{
    return access(path, W_OK) != 0 && (errno == EACCES || errno == EPERM || errno == EROFS);
}

int fs_directory_exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

FileStamp fs_file_stamp(const char *path)
{
    FileStamp stamp = { 0, 0, 0 };
    struct stat info;
    if (stat(path, &info) == 0 && !S_ISDIR(info.st_mode))
    {
        stamp.exists = 1;
        stamp.modified = (long long)info.st_mtim.tv_sec * 1000000000LL + info.st_mtim.tv_nsec;
        stamp.size = (long long)info.st_size;
    }
    return stamp;
}

int fs_copy_file(const char *from, const char *to)
{
    size_t length;
    char *data = fs_read_all(from, &length);
    if (data == NULL)
    {
        return -1;
    }
    int result = fs_write_all(to, data, length);
    free(data);
    if (result == 0)
    {
        struct stat info;
        if (stat(from, &info) == 0)
        {
            chmod(to, info.st_mode & 07777);
        }
    }
    return result;
}

/* Removes "." and resolves ".." in an absolute path. */
static char *normalize(const char *path)
{
    StringList parts;
    strlist_init(&parts);
    const char *start = path;
    while (*start != '\0')
    {
        while (*start == '/')
        {
            start++;
        }
        const char *end = start;
        while (*end != '\0' && *end != '/')
        {
            end++;
        }
        size_t length = (size_t)(end - start);
        if (length == 0 || (length == 1 && start[0] == '.'))
        {
            /* skip */
        }
        else if (length == 2 && start[0] == '.' && start[1] == '.')
        {
            if (parts.length > 0)
            {
                strlist_remove_at(&parts, parts.length - 1);
            }
        }
        else
        {
            strlist_add_owned(&parts, mem_strndup(start, length));
        }
        start = end;
    }
    StringBuilder result;
    sb_init(&result);
    for (int i = 0; i < parts.length; i++)
    {
        sb_append_char(&result, '/');
        sb_append(&result, parts.data[i]);
    }
    if (parts.length == 0)
    {
        sb_append_char(&result, '/');
    }
    strlist_free(&parts);
    return sb_take(&result);
}

char *fs_full_path(const char *path)
{
    if (path[0] == '/')
    {
        return normalize(path);
    }
    char *current = fs_current_directory();
    char *joined = fs_join(current, path);
    char *result = normalize(joined);
    free(current);
    free(joined);
    return result;
}

char *fs_current_directory(void)
{
    size_t size = 256;
    for (;;)
    {
        char *buffer = mem_alloc(size);
        if (getcwd(buffer, size) != NULL)
        {
            return buffer;
        }
        free(buffer);
        if (errno != ERANGE)
        {
            return mem_strdup(".");
        }
        size *= 2;
    }
}

char *fs_executable_directory(void)
{
    char buffer[4096];
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0)
    {
        return mem_strdup(".");
    }
    buffer[length] = '\0';
    return fs_directory_name(buffer);
}

int fs_list_directory(const char *path, int folders, StringList *names)
{
    DIR *directory = opendir(path);
    if (directory == NULL)
    {
        return 0;
    }
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }
        char *full = fs_join(path, entry->d_name);
        int is_folder = fs_directory_exists(full);
        free(full);
        if (is_folder == (folders != 0))
        {
            strlist_add(names, entry->d_name);
        }
    }
    closedir(directory);
    return 1;
}

int fs_is_rooted(const char *path)
{
    return path[0] == '/';
}

#endif

int fs_change_directory(const char *path)
{
#ifdef _WIN32
    wchar_t *wide_path = wide(path);
    BOOL ok = SetCurrentDirectoryW(wide_path);
    free(wide_path);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "Could not find a part of the path '%s'.", path);
        return -1;
    }
    return 0;
#else
    if (chdir(path) != 0)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

int fs_replace_file(const char *from, const char *to)
{
#ifdef _WIN32
    wchar_t *wide_from = wide(from);
    wchar_t *wide_to = wide(to);
    BOOL ok = MoveFileExW(wide_from, wide_to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(wide_from);
    free(wide_to);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "cannot replace %s (error %lu)", to, (unsigned long)GetLastError());
        return -1;
    }
    return 0;
#else
    if (rename(from, to) != 0)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

int fs_delete_file(const char *path)
{
#ifdef _WIN32
    wchar_t *wide_path = wide(path);
    BOOL ok = DeleteFileW(wide_path);
    free(wide_path);
    if (!ok && GetLastError() != ERROR_FILE_NOT_FOUND)
    {
        snprintf(last_error, sizeof(last_error), "cannot delete %s (error %lu)", path, (unsigned long)GetLastError());
        return -1;
    }
    return 0;
#else
    if (unlink(path) != 0 && errno != ENOENT)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

char *fs_fixed_path(const char *path)
{
#ifdef _WIN32
    return fs_full_path(path);
#else
    if (fs_is_rooted(path))
    {
        return mem_strdup(path);
    }
    char *folder = fs_current_directory();
    char *fixed = fs_join(folder, path);
    free(folder);
    return fixed;
#endif
}

int fs_same_stamp(const FileStamp *a, const FileStamp *b)
{
    return a->exists == b->exists && a->modified == b->modified && a->size == b->size;
}

char *fs_read_all(const char *path, size_t *length)
{
    FILE *file = open_file(path, "rb");
    if (file == NULL)
    {
        remember_error(errno);
        return NULL;
    }
    StringBuilder data;
    sb_init(&data);
    char buffer[65536];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        sb_append_n(&data, buffer, count);
    }
    int failed = ferror(file);
    fclose(file);
    if (failed)
    {
        remember_error(EIO);
        sb_free(&data);
        return NULL;
    }
    *length = data.length;
    return sb_take(&data);
}

int fs_write_all(const char *path, const char *data, size_t length)
{
    FILE *file = open_file(path, "wb");
    if (file == NULL)
    {
        remember_error(errno);
        return errno != 0 ? errno : -1;
    }
    size_t written = length > 0 ? fwrite(data, 1, length, file) : 0;
    int failed = written != length;
    if (fclose(file) != 0)
    {
        failed = 1;
    }
    if (failed)
    {
        remember_error(errno != 0 ? errno : EIO);
        return -1;
    }
    return 0;
}

char *fs_join(const char *folder, const char *name)
{
    StringBuilder result;
    sb_init(&result);
    sb_append(&result, folder);
    size_t length = strlen(folder);
    if (length > 0 && !fs_is_separator(folder[length - 1]))
    {
        sb_append_char(&result, fs_separator());
    }
    sb_append(&result, name);
    return sb_take(&result);
}

const char *fs_file_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; p++)
    {
        if (fs_is_separator(*p) || (fs_separator() == '\\' && *p == ':'))
        {
            name = p + 1;
        }
    }
    return name;
}

char *fs_directory_name(const char *path)
{
    const char *name = fs_file_name(path);
    size_t length = (size_t)(name - path);
    while (length > 1 && fs_is_separator(path[length - 1]))
    {
        length--;
    }
    if (length == 1 && fs_is_separator(path[0]))
    {
        return mem_strdup(fs_separator() == '/' ? "/" : "\\");
    }
    return mem_strndup(path, length);
}

char *fs_folder_of(const char *path)
{
    char *folder = fs_directory_name(path);
    size_t length = strlen(folder);
    if (length == 0 || folder[length - 1] != ':' || fs_separator() != '\\')
    {
        return folder;
    }
    /* "C:" alone means the current folder of that drive. */
    char *root = fs_join(folder, "");
    free(folder);
    return root;
}

char *fs_link_target(const char *path)
{
#ifdef _WIN32
    (void)path;
    return NULL;
#else
    char *target = realpath(path, NULL);
    if (target == NULL || strcmp(target, path) == 0)
    {
        free(target);
        return NULL;
    }
    return target;
#endif
}

static int same_part(const char *a, size_t a_length, const char *b, size_t b_length)
{
    if (a_length != b_length)
    {
        return 0;
    }
    for (size_t i = 0; i < a_length; i++)
    {
        char x = a[i];
        char y = b[i];
        if (fs_ignores_case())
        {
            if (x >= 'A' && x <= 'Z')
            {
                x = (char)(x + 32);
            }
            if (y >= 'A' && y <= 'Z')
            {
                y = (char)(y + 32);
            }
        }
        if (x != y)
        {
            return 0;
        }
    }
    return 1;
}

/* Splits a path into its parts (start offsets and lengths). */
static int split_parts(const char *path, int *starts, int *lengths, int capacity)
{
    int count = 0;
    int i = 0;
    while (path[i] != '\0' && count < capacity)
    {
        while (fs_is_separator(path[i]))
        {
            i++;
        }
        if (path[i] == '\0')
        {
            break;
        }
        int start = i;
        while (path[i] != '\0' && !fs_is_separator(path[i]))
        {
            i++;
        }
        starts[count] = start;
        lengths[count] = i - start;
        count++;
    }
    return count;
}

/* Finds the next part of a path at *cursor, skipping separators; returns 0 at the end of the path. */
static int next_part(const char **cursor, const char **start, size_t *length)
{
    const char *p = *cursor;
    while (fs_is_separator(*p))
    {
        p++;
    }
    if (*p == '\0')
    {
        *cursor = p;
        return 0;
    }
    *start = p;
    while (*p != '\0' && !fs_is_separator(*p))
    {
        p++;
    }
    *length = (size_t)(p - *start);
    *cursor = p;
    return 1;
}

int fs_is_inside(const char *folder, const char *path)
{
    if (!fs_is_rooted(folder) || !fs_is_rooted(path))
    {
        return 0;
    }
    const char *folder_cursor = folder;
    const char *path_cursor = path;
    const char *folder_part;
    const char *path_part;
    size_t folder_length;
    size_t path_length;
    while (next_part(&folder_cursor, &folder_part, &folder_length))
    {
        if (!next_part(&path_cursor, &path_part, &path_length) ||
            !same_part(folder_part, folder_length, path_part, path_length))
        {
            return 0;
        }
    }
    return next_part(&path_cursor, &path_part, &path_length);
}

/* True for a folder with nothing above it: "/" or "\\", and on Windows "C:" or a share "\\\\server\\share". */
static int is_root_folder(const char *folder, size_t length)
{
    if (length == 0 || (length == 1 && fs_is_separator(folder[0])))
    {
        return 1;
    }
    if (fs_separator() != '\\')
    {
        return 0;
    }
    if (length == 2 && folder[1] == ':')
    {
        return 1;
    }
    if (length > 2 && fs_is_separator(folder[0]) && fs_is_separator(folder[1]))
    {
        enum { SHARE_PARTS = 2 };
        int starts[SHARE_PARTS + 1];
        int lengths[SHARE_PARTS + 1];
        char *copy = mem_strndup(folder, length);
        int parts = split_parts(copy, starts, lengths, SHARE_PARTS + 1);
        free(copy);
        return parts <= SHARE_PARTS;
    }
    return 0;
}

char *fs_parent_folder(const char *folder)
{
    size_t length = strlen(folder);
    while (length > 1 && fs_is_separator(folder[length - 1]))
    {
        length--;
    }
    if (is_root_folder(folder, length))
    {
        return NULL;
    }
    char *trimmed = mem_strndup(folder, length);
    char *parent = fs_directory_name(trimmed);
    free(trimmed);
    if (parent[0] == '\0')
    {
        free(parent);
        return NULL; /* a relative name with no folder in it */
    }
    if (fs_separator() == '\\' && strlen(parent) == 2 && parent[1] == ':')
    {
        char *drive_top = fs_join(parent, "");
        free(parent);
        return drive_top;
    }
    return parent;
}

char *fs_relative_path(const char *folder, const char *path)
{
    enum { MAX_PARTS = 256 };
    int folder_starts[MAX_PARTS];
    int folder_lengths[MAX_PARTS];
    int path_starts[MAX_PARTS];
    int path_lengths[MAX_PARTS];
    int folder_count = split_parts(folder, folder_starts, folder_lengths, MAX_PARTS);
    int path_count = split_parts(path, path_starts, path_lengths, MAX_PARTS);
    int common = 0;
    while (common < folder_count && common < path_count &&
           same_part(folder + folder_starts[common], (size_t)folder_lengths[common],
                     path + path_starts[common], (size_t)path_lengths[common]))
    {
        common++;
    }
    if (common == 0 && fs_separator() == '\\')
    {
        return mem_strdup(path); /* different drives */
    }
    StringBuilder result;
    sb_init(&result);
    for (int i = common; i < folder_count; i++)
    {
        if (result.length > 0)
        {
            sb_append_char(&result, fs_separator());
        }
        sb_append(&result, "..");
    }
    for (int i = common; i < path_count; i++)
    {
        if (result.length > 0)
        {
            sb_append_char(&result, fs_separator());
        }
        sb_append_n(&result, path + path_starts[i], (size_t)path_lengths[i]);
    }
    if (result.length == 0)
    {
        sb_append_char(&result, '.');
    }
    return sb_take(&result);
}
