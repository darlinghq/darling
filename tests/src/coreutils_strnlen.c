/*
 * CoreUtils strnlen export, defining-image check, and guard-page boundary test.
 */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

typedef size_t (*strnlen_fn)(const char *, size_t);

int main(void) {
    void *h = dlopen("/System/Library/PrivateFrameworks/CoreUtils.framework/CoreUtils", RTLD_NOW);
    if (!h) {
        fprintf(stderr, "dlopen CoreUtils failed: %s\n", dlerror());
        return 1;
    }
    strnlen_fn fn = (strnlen_fn)dlsym(h, "strnlen");
    if (!fn) {
        fprintf(stderr, "missing CoreUtils strnlen\n");
        return 2;
    }
    Dl_info info = {0};
    if (!dladdr((void *)fn, &info) || !info.dli_fname || !strstr(info.dli_fname, "CoreUtils")) {
        fprintf(stderr, "strnlen resolved from wrong image: %s\n",
                (info.dli_fname ? info.dli_fname : "(null)"));
        return 10;
    }
    if (fn("", 0) != 0 || fn("", 10) != 0) return 3;
    if (fn("hello", 0) != 0 || fn("hello", 3) != 3) return 4;
    if (fn("hello", 5) != 5 || fn("hello", 100) != 5) return 5;

    long ps = sysconf(_SC_PAGESIZE);
    if (ps <= 0) return 6;
    char *buf = (char *)mmap(NULL, (size_t)ps * 2, PROT_READ | PROT_WRITE,
                             MAP_PRIVATE | MAP_ANON, -1, 0);
    if (buf == MAP_FAILED) return 7;
    if (mprotect(buf + ps, (size_t)ps, PROT_NONE) != 0) {
        munmap(buf, (size_t)ps * 2);
        return 8;
    }
    memcpy(buf + ps - 4, "abcd", 4);
    size_t got = fn(buf + ps - 4, 4);
    munmap(buf, (size_t)ps * 2);
    if (got != 4) {
        fprintf(stderr, "guard-page strnlen expected 4, got %zu\n", got);
        return 9;
    }
    printf("PASS coreutils_strnlen (%s)\n", info.dli_fname);
    return 0;
}
