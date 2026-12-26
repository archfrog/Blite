#include "leak_check.h"

/* gcc says it builds with AddressSanitizer with __SANITIZE_ADDRESS__, clang with __has_feature (which gcc 14 has too). */
#if defined(__SANITIZE_ADDRESS__)
#define LEAK_CHECK_BUILD 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define LEAK_CHECK_BUILD 1
#endif
#endif

#ifdef LEAK_CHECK_BUILD

#include <sanitizer/lsan_interface.h>
#include <unistd.h>

bool leak_check_available(void)
{
    return true;
}

void leak_check_and_exit(void)
{
    int leaks = __lsan_do_recoverable_leak_check();
    _exit(leaks != 0 ? 1 : 0);
}

#else

bool leak_check_available(void)
{
    return false;
}

void leak_check_and_exit(void)
{
}

#endif
