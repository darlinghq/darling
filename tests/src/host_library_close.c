// Copyright (C) 2026 Lubos Dolezel
//
// Guest code closes the host libraries it opened through the elf_calls table (dlopen/dlclose, as OpenGL does with
// the host libEGL when one of its functions is missing): dlclose and dlclose_fatal return 0 for an open handle, and
// the process goes on. On arm64 a closed library stays usable (the library stays loaded, as POSIX allows), a reopen
// gives the same handle, and a handle that was never opened is refused with a dlerror() message instead of ending
// the process.
//
// build: guest-cc.sh -o t host_library_close.c -I<darling>/src/startup/mldr/elfcalls
// (elfcalls.h declares the table of host calls that libsystem_kernel exports as _elfcalls)
#include <elfcalls.h>
#include <stdio.h>
#include <string.h>

extern struct elf_calls *_elfcalls;

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
    CHECK(_elfcalls != NULL);
    if (!_elfcalls)
        return 1;

    void *libc = _elfcalls->dlopen("libc.so.6");
    CHECK(libc != NULL);
    size_t (*host_strlen)(const char *) = libc ? _elfcalls->dlsym(libc, "strlen") : NULL;
    CHECK(host_strlen != NULL);
    if (host_strlen)
        CHECK(host_strlen("abc") == 3);
    CHECK(_elfcalls->dlclose(libc) == 0);

    void *again = _elfcalls->dlopen("libc.so.6");
    CHECK(again != NULL);
    CHECK(_elfcalls->dlclose_fatal(again) == 0);

#if defined(__arm64__) || defined(__aarch64__)
    // the library is still loaded and the function the guest got from it still works
    if (host_strlen)
        CHECK(host_strlen("abcdef") == 6);
    CHECK(again == libc);
    _elfcalls->dlerror();
    static int not_a_library;
    CHECK(_elfcalls->dlclose(&not_a_library) != 0);
    const char *error = _elfcalls->dlerror();
    CHECK(error != NULL && strlen(error) > 0);
#endif

    if (g_failures == 0)
        printf("PASS\n");
    return g_failures != 0;
}
