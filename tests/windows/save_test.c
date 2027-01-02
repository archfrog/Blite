/*
 * Checks fs_save_file and fs_is_root on Windows, where the tests in tests/ can't run: attributes, hard links, read-only files
 * (also by their permissions), files shared with others, new and empty files, no temporary files left, and the top folders of
 * drives and shares; the reasons given for failures (error_reason.h); and paths longer than MAX_PATH, which work although the
 * program has no long-path manifest, as Blite on a Windows without LongPathsEnabled (windows_path.h). CI runs it on its Windows runners ("make windows-tests"); it also runs under Wine. It works in a new folder
 * in %TEMP%. Exits with 0 if every check passed.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <windows.h>

#include "foundation/string_list.h"
#include "platform/error_reason.h"
#include "platform/file_system.h"
#include "platform/windows_path.h"

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
    {
        failures++;
    }
}

static bool has_text(const char *path, const char *text)
{
    size_t length = 0;
    char *data = fs_read_all(path, &length);
    bool same = data != NULL && length == strlen(text) && memcmp(data, text, length) == 0;
    free(data);
    return same;
}

static int leftovers(void)
{
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA("*.blite-*", &found);
    if (search == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    int count = 0;
    do
    {
        printf("      left: %s\n", found.cFileName);
        count++;
    }
    while (FindNextFileA(search, &found));
    FindClose(search);
    return count;
}

/* Wine has no icacls that denies anything. */
static bool runs_under_wine(void)
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll != NULL && GetProcAddress(ntdll, "wine_get_version") != NULL;
}

/* A file without the read-only attribute, whose permissions deny writing, in a folder that takes new files. */
static void check_denied_file(void)
{
    if (runs_under_wine())
    {
        printf("skip  a file whose permissions deny writing (Wine)\n");
        return;
    }
    fs_write_all("denied.txt", "old", 3);
    check(!fs_is_read_only("denied.txt"), "an ordinary file is not read-only");
    check(system("icacls denied.txt /deny *S-1-1-0:(WD) >NUL") == 0, "deny everyone to write a file");
    check(fs_is_read_only("denied.txt"), "  it is read-only");
    check(fs_save_file("denied.txt", "new", 3) != 0, "  saving it fails");
    printf("      message: %s\n", fs_last_error());
    check(has_text("denied.txt", "old"), "  and leaves it as it was");
    system("icacls denied.txt /remove:d *S-1-1-0 >NUL");
    check(fs_save_file("denied.txt", "new", 3) == 0 && has_text("denied.txt", "new"), "  and it can be saved when allowed again");
}

/* A file that somebody else was given access to: saving, which puts a new file in its place, must not take that away. */
static void check_shared_file(void)
{
    if (runs_under_wine())
    {
        printf("skip  a file shared with others (Wine)\n");
        return;
    }
    fs_write_all("shared.txt", "old", 3);
    system("icacls shared.txt > first.txt");
    check(system("icacls shared.txt /grant *S-1-5-32-546:(R) >NUL") == 0, "let the Guests group read a file");
    system("icacls shared.txt > before.txt");
    check(fs_save_file("shared.txt", "new", 3) == 0 && has_text("shared.txt", "new"), "  it can be saved");
    system("icacls shared.txt > after.txt");
    size_t length = 0;
    char *first = fs_read_all("first.txt", &length);
    char *before = fs_read_all("before.txt", &length);
    check(first != NULL && before != NULL && strcmp(first, before) != 0, "  its permissions had been changed");
    bool is_same = before != NULL && has_text("after.txt", before);
    check(is_same, "  and are the same after saving");
    if (!is_same)
    {
        system("type before.txt after.txt");
    }
    free(first);
    free(before);
}

/* A file that another program has open, and lets nobody else write, is in use, not read-only. */
static void check_file_in_use(void)
{
    fs_write_all("used.txt", "old", 3);
    HANDLE file = CreateFileA("used.txt", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    check(file != INVALID_HANDLE_VALUE && !fs_is_read_only("used.txt"), "a file in use is not read-only");
    check(fs_save_file("used.txt", "new", 3) != 0, "  saving it fails");
    printf("      message: %s\n", fs_last_error());
    check(strcmp(fs_last_error(), "File in use by another program") == 0, "  with \"File in use by another program\"");
    CloseHandle(file);
    check(has_text("used.txt", "old"), "  and leaves it as it was");
    check(!fs_is_read_only("."), "a folder is not a read-only file");
    check(!fs_is_read_only("missing.txt"), "a missing file is not read-only");
}

/* The reasons are the same as on Linux for the errors the two share; others get Windows' own text and the number. */
static void check_reasons(void)
{
    check(strcmp(error_reason_of_windows(ERROR_ACCESS_DENIED).text, error_reason_of_errno(EACCES).text) == 0 &&
          strcmp(error_reason_of_errno(EACCES).text, "Permission denied") == 0, "ERROR_ACCESS_DENIED and EACCES read alike");
    check(strcmp(error_reason_of_windows(ERROR_PATH_NOT_FOUND).text, "No such file or directory") == 0 &&
          strcmp(error_reason_of_errno(ENOENT).text, "No such file or directory") == 0, "ERROR_PATH_NOT_FOUND and ENOENT too");
    check(strcmp(error_reason_of_windows(ERROR_DISK_FULL).text, "No space left on device") == 0, "ERROR_DISK_FULL");
    ErrorReason reason = error_reason_of_windows(ERROR_CANCELLED);
    const char *other = reason.text;
    printf("      ERROR_CANCELLED: %s\n", other);
    size_t length = strlen(other);
    check(length > 13 && strcmp(other + length - 13, " (error 1223)") == 0, "  another error: Windows' text and the number");
    check(strcmp(error_reason_of_windows(0xFFFFFFF0ul).text, "error 4294967280") == 0, "  one without a text: the number");
    check(fs_change_directory("missing-folder") != 0 && strcmp(fs_last_error(), "No such file or directory") == 0,
          "a missing folder can't be entered: \"No such file or directory\"");
}

/* True if `wide` is `expected` (ASCII). */
static bool is_wide(const wchar_t *wide, const char *expected)
{
    size_t length = strlen(expected);
    if (wcslen(wide) != length)
    {
        return false;
    }
    for (size_t i = 0; i < length; i++)
    {
        if (wide[i] != (wchar_t)(unsigned char)expected[i])
        {
            return false;
        }
    }
    return true;
}

/* A folder 8 names deep, over 300 characters as a full path, in the current folder. */
static const char *const deep_folder = "long_folder_name_0_abcdefghijklmnopqrstuvwxyz\\long_folder_name_1_abcdefghijklmnopqrstuvwxyz\\"
                                       "long_folder_name_2_abcdefghijklmnopqrstuvwxyz\\long_folder_name_3_abcdefghijklmnopqrstuvwxyz\\"
                                       "long_folder_name_4_abcdefghijklmnopqrstuvwxyz\\long_folder_name_5_abcdefghijklmnopqrstuvwxyz";

static void check_long_paths(void)
{
    wchar_t *wide = windows_path_for_api("a.txt");
    check(is_wide(wide, "a.txt"), "a short path goes to Windows as it is");
    free(wide);
    wide = windows_path_for_api("\\\\?\\C:\\x");
    check(is_wide(wide, "\\\\?\\C:\\x"), "  and one with the prefix too");
    free(wide);
    char share[400];
    snprintf(share, sizeof(share), "\\\\server\\share\\%s\\f.txt", deep_folder);
    wide = windows_path_for_api(share);
    char expected[420];
    snprintf(expected, sizeof(expected), "\\\\?\\UNC\\server\\share\\%s\\f.txt", deep_folder);
    check(is_wide(wide, expected), "a long path on a share gets \\\\?\\UNC\\");
    free(wide);

    check(fs_create_private_folder(deep_folder) == 0 && fs_directory_exists(deep_folder), "make a folder over 300 characters deep");
    char file[400];
    snprintf(file, sizeof(file), "%s\\deep.txt", deep_folder);
    char *full = fs_full_path(file);
    printf("      %d characters: %s\n", (int)strlen(full), full);
    check(strlen(full) > 300 && strncmp(full, "\\\\?\\", 4) != 0, "  its full path has no prefix");
    check(fs_save_file(full, "deep", 4) == 0 && has_text(full, "deep"), "  save a file in it and read it back");
    check(fs_file_exists(full) && fs_file_stamp(full).exists, "  it exists");
    check(fs_save_file(full, "again", 5) == 0 && has_text(full, "again"), "  save it again, replacing it");
    StringList names;
    strlist_init(&names);
    check(fs_list_directory(deep_folder, false, &names) && names.length == 1 && strcmp(names.data[0], "deep.txt") == 0,
          "  list the folder: the file, and no temporary one");
    strlist_free(&names);
    check(fs_delete_file(full) == 0 && !fs_file_exists(full), "  delete the file");
    free(full);
}

static void check_roots(void)
{
    static const char *const roots[] = { "C:\\", "C:/", "\\", "\\\\server\\share\\", "\\\\server\\share", "//server/share/" };
    static const char *const others[] = { "", "C:\\x\\", "\\x\\", "\\\\server\\share\\x\\", "x\\", "..\\" };
    for (size_t i = 0; i < sizeof(roots) / sizeof(roots[0]); i++)
    {
        printf("      %s\n", roots[i]);
        check(fs_is_root(roots[i]), "  has no folder above it");
    }
    for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++)
    {
        printf("      \"%s\"\n", others[i]);
        check(!fs_is_root(others[i]), "  is not a root folder");
    }
}

/* Makes a new, empty folder in %TEMP% and goes into it; 0 if it could. */
static int enter_new_folder(void)
{
    char folder[MAX_PATH];
    DWORD length = GetTempPathA(MAX_PATH, folder);
    if (length == 0 || length > MAX_PATH - 40)
    {
        return -1;
    }
    /* The process id alone can come again (Wine reuses them); with the time it doesn't. */
    snprintf(folder + length, MAX_PATH - length, "blite-save-test-%lu-%lu", (unsigned long)GetCurrentProcessId(),
             (unsigned long)GetTickCount());
    printf("in %s\n", folder);
    return CreateDirectoryA(folder, NULL) && SetCurrentDirectoryA(folder) ? 0 : -1;
}

int main(void)
{
    if (enter_new_folder() != 0)
    {
        printf("FAIL  cannot make a folder in %%TEMP%%\n");
        return 1;
    }
    fs_write_all("a.txt", "old\r\n", 5);
    SetFileAttributesA("a.txt", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE);
    check(fs_save_file("a.txt", "new\r\n", 5) == 0, "save an existing file");
    check(has_text("a.txt", "new\r\n"), "  it has the new text");
    DWORD attributes = GetFileAttributesA("a.txt");
    check((attributes & FILE_ATTRIBUTE_HIDDEN) != 0, "  it is still hidden");
    check(fs_save_file("a.txt", "again\r\n", 7) == 0 && has_text("a.txt", "again\r\n"), "  and can be saved again");

    DeleteFileA("n.txt");
    check(fs_save_file("n.txt", "x", 1) == 0 && has_text("n.txt", "x"), "save a new file");
    check((GetFileAttributesA("n.txt") & FILE_ATTRIBUTE_HIDDEN) == 0, "  it is not hidden");

    fs_write_all("h1.txt", "old", 3);
    DeleteFileA("h2.txt");
    check(CreateHardLinkA("h2.txt", "h1.txt", NULL) != 0, "make a hard link");
    check(fs_save_file("h1.txt", "new", 3) == 0, "save a file with two names");
    check(has_text("h2.txt", "new"), "  the other name has the new text");

    SetFileAttributesA("ro.txt", FILE_ATTRIBUTE_NORMAL);
    fs_write_all("ro.txt", "old", 3);
    SetFileAttributesA("ro.txt", FILE_ATTRIBUTE_READONLY);
    check(fs_save_file("ro.txt", "new", 3) != 0, "saving a read-only file fails");
    printf("      message: %s\n", fs_last_error());
    check(strcmp(fs_last_error(), "Permission denied") == 0, "  with \"Permission denied\", as on Linux");
    check(has_text("ro.txt", "old"), "  and leaves it as it was");
    SetFileAttributesA("ro.txt", FILE_ATTRIBUTE_NORMAL);

    check_denied_file();
    check_shared_file();
    check_file_in_use();
    check_reasons();
    check_long_paths();
    check_roots();

    check(fs_save_file("empty.txt", "", 0) == 0 && has_text("empty.txt", ""), "save an empty file");
    check(leftovers() == 0, "no temporary files are left");
    printf("%s\n", failures == 0 ? "all ok" : "FAILURES");
    return failures != 0;
}
