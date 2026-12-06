// Copyright (C) 2026 Lubos Dolezel
//
// Host libraries loaded into a guest process (host Vulkan drivers such as the
// one under Metal, EGL, OpenCL) run with the guest's environment but see the real
// Linux file system, where the guest's HOME (/Users/<name>) does not exist,
// so Mesa cannot create its shader cache there. Every process must therefore
// start with the host C library's MESA_SHADER_CACHE_DIR pointing at the guest
// user's Library/Caches/Mesa inside the prefix, whether or not it ever loads
// OpenGL; the guest and its children must not see the variable. With a cache
// location chosen by the user, or the cache turned off, nothing is changed.
//
// build: guest-cc.sh -o t host_shader_cache_env.c -I<darling>/src/startup/mldr/elfcalls
// (elfcalls.h declares the table of host calls that libsystem_kernel exports as _elfcalls)
#include <elfcalls.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern struct elf_calls *_elfcalls;

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
    CHECK(_elfcalls != NULL);
    void *libc = _elfcalls ? _elfcalls->dlopen("libc.so.6") : NULL;
    CHECK(libc != NULL);
    char *(*host_getenv)(const char *) = libc ? _elfcalls->dlsym(libc, "getenv") : NULL;
    CHECK(host_getenv != NULL);
    if (!host_getenv) {
        printf("FAIL\n");
        return 1;
    }

    int user_chose = getenv("MESA_SHADER_CACHE_DIR") || getenv("MESA_SHADER_CACHE_DISABLE")
        || getenv("MESA_GLSL_CACHE_DIR") || getenv("MESA_GLSL_CACHE_DISABLE") || getenv("XDG_CACHE_HOME");
    const char *prefix = getenv("DARLING_PREFIX");
    const char *home = getenv("HOME");
    // Without an absolute prefix and home there is nothing to point the cache at.
    int located = prefix && prefix[0] == '/' && home && home[0] == '/';
    if (!user_chose && located) {
        char expected[4096];
        snprintf(expected, sizeof(expected), "%s%s/Library/Caches/Mesa", prefix, home);
        const char *host = host_getenv("MESA_SHADER_CACHE_DIR");
        printf("host MESA_SHADER_CACHE_DIR: %s\n", host ? host : "(unset)");
        CHECK(host != NULL && strcmp(host, expected) == 0);
        // The cache location is for host libraries only.
        CHECK(getenv("MESA_SHADER_CACHE_DIR") == NULL);
        CHECK(system("test -z \"$MESA_SHADER_CACHE_DIR\"") == 0);
    } else {
        printf("%s, not checked\n", user_chose ? "a shader cache setting was chosen by the user"
            : "DARLING_PREFIX or HOME is not an absolute path");
    }

    printf("%s\n", g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
