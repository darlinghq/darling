// For appkit_document_safe_write: refuses access() for paths holding "/safewrite-locked" with the error the test sets.
// The user of a guest can write whatever a file's permissions say, so a file cannot be made unwritable there.
#include <errno.h>
#include <string.h>
#include <unistd.h>

int darlingSafeWriteErrno; // 0: refuse nothing
int darlingSafeWriteFired;

static int my_access(const char* path, int mode) {
    if (darlingSafeWriteErrno != 0 && strstr(path, "/safewrite-locked") != NULL) {
        darlingSafeWriteFired++;
        errno = darlingSafeWriteErrno;
        return -1;
    }
    return access(path, mode);
}

__attribute__((used, section("__DATA,__interpose"))) static const struct {
    const void* replacement;
    const void* replacee;
} interposers[] = { { (const void*)my_access, (const void*)access } };
