// For appkit_document_safe_write: refuses, with the error the test sets, access() asking whether the one file it names
// may be written, and mkdtemp() in folders holding "/safewrite-nofolder".
// The user of a guest can write whatever a file's permissions say, so a file cannot be made unwritable there.
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int darlingSafeWriteErrno; // 0: refuse nothing
int darlingSafeWriteFired;
char darlingSafeWritePath[1024]; // the one file access() refuses

static int my_access(const char* path, int mode) {
    if (darlingSafeWriteErrno != 0 && (mode & W_OK) != 0 && strcmp(path, darlingSafeWritePath) == 0) {
        darlingSafeWriteFired++;
        errno = darlingSafeWriteErrno;
        return -1;
    }
    return access(path, mode);
}

static char* my_mkdtemp(char* pattern) {
    if (darlingSafeWriteErrno != 0 && strstr(pattern, "/safewrite-nofolder") != NULL) {
        darlingSafeWriteFired++;
        errno = darlingSafeWriteErrno;
        return NULL;
    }
    return mkdtemp(pattern);
}

__attribute__((used, section("__DATA,__interpose"))) static const struct {
    const void* replacement;
    const void* replacee;
} interposers[] = { { (const void*)my_access, (const void*)access },
    { (const void*)my_mkdtemp, (const void*)mkdtemp } };
