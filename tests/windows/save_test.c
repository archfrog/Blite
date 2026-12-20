/*
 * Checks fs_save_file on Windows, where the tests in tests/ can't run: attributes, hard links, read-only files, new and empty
 * files, and no temporary files left. CI runs it on its Windows runners ("make windows-tests"); it also runs under Wine. It works
 * in a new folder in %TEMP%. Exits with 0 if every check passed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "platform/file_system.h"

static int failures = 0;

static void check(int ok, const char *what)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
    {
        failures++;
    }
}

static int has_text(const char *path, const char *text)
{
    size_t length = 0;
    char *data = fs_read_all(path, &length);
    int same = data != NULL && length == strlen(text) && memcmp(data, text, length) == 0;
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
    check(has_text("ro.txt", "old"), "  and leaves it as it was");
    SetFileAttributesA("ro.txt", FILE_ATTRIBUTE_NORMAL);

    check(fs_save_file("empty.txt", "", 0) == 0 && has_text("empty.txt", ""), "save an empty file");
    check(leftovers() == 0, "no temporary files are left");
    printf("%s\n", failures == 0 ? "all ok" : "FAILURES");
    return failures != 0;
}
