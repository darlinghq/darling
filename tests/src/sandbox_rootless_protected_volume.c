#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>

#define EXPECT(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); return 1; } } while (0)

// libSystem (through libsystem_sandbox) exports rootless_protected_volume(const char *), which has no public header.
// Darling has no rootless protection, so an existing path is on no protected volume. The error behaviour is a QUIRK
// observed on macOS 26.7.3 and 10.14.4: -1 with ENOENT for a missing or empty path and -1 with EFAULT for NULL.
int main(void) {
    int (*protected_volume)(const char *) = dlsym(RTLD_DEFAULT, "rootless_protected_volume");
    EXPECT(protected_volume != NULL, "rootless_protected_volume is exported");

    EXPECT(protected_volume("/") == 0, "an existing path is on no protected volume");
    EXPECT(protected_volume("/usr") == 0, "an existing directory is on no protected volume");
    errno = 0;
    EXPECT(protected_volume("/nonexistent-rootless-protected-volume") == -1 && errno == ENOENT, "QUIRK: a missing path gives -1 and ENOENT");
    errno = 0;
    EXPECT(protected_volume("") == -1 && errno == ENOENT, "QUIRK: an empty path gives -1 and ENOENT");
    errno = 0;
    EXPECT(protected_volume(NULL) == -1 && errno == EFAULT, "QUIRK: NULL gives -1 and EFAULT");
    printf("PASS: rootless_protected_volume\n");
    return 0;
}
