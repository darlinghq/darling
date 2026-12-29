// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: FSAllocateFork() leaves the logical size and the mark of the fork alone, reports the requested bytes
// past the end of the fork (as observed on macOS 10.14.4) and gives fnOpnErr for a reference that is not open.
//
// Build: clang file_manager_allocate_fork.c -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static int allocated(FSIORefNum fork, UInt16 mode, SInt64 offset, UInt64 request, UInt64 expected)
{
    UInt64 actual = 777;
    SInt64 size = -1, mark = -1;

    return FSAllocateFork(fork, kFSAllocDefaultFlags, mode, offset, request, &actual) == noErr && actual == expected
        && FSGetForkSize(fork, &size) == noErr && size == 3 && FSGetForkPosition(fork, &mark) == noErr && mark == 0;
}

int main(void)
{
    char path[] = "/tmp/file-manager-allocate.XXXXXX";
    int fd = mkstemp(path);
    FSRef ref;
    FSIORefNum fork;

    if (fd < 0 || write(fd, "abc", 3) != 3)
        return 1;
    close(fd);
    if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr || FSOpenFork(&ref, 0, NULL, fsRdWrPerm, &fork) != noErr)
        return 1;

    report("within the fork", allocated(fork, fsFromStart, 0, 1, 0));
    report("past the end", allocated(fork, fsFromStart, 0, 5000, 4997));
    report("from the end", allocated(fork, fsFromLEOF, 0, 100000, 100000));
    report("offset", allocated(fork, fsFromStart, 100, 10, 107));
    report("no actualCount", FSAllocateFork(fork, kFSAllocDefaultFlags, fsFromStart, 0, 10, NULL) == noErr);
    FSCloseFork(fork);
    report("closed", FSAllocateFork(fork, kFSAllocDefaultFlags, fsFromStart, 0, 10, NULL) == fnOpnErr);

    unlink(path);
    return failures != 0;
}
