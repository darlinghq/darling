// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: ReleaseResource(), DetachResource() and ChangedResource() of a handle that is not a resource (NULL
// included) set ResError() to resNotFound (Resource Manager reference) and leave the handle alone.
//
// Build: clang carboncore_resource_not_found.c -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;

static void report(const char *name, void (*call)(Handle), Handle handle)
{
    call(handle);
    int ok = ResError() == resNotFound;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    fflush(stdout);
    failures += !ok;
}

int main(void)
{
    Handle handle = NewHandle(4);

    report("ReleaseResource NULL", ReleaseResource, NULL);
    report("ReleaseResource plain handle", ReleaseResource, handle);
    report("DetachResource NULL", DetachResource, NULL);
    report("DetachResource plain handle", DetachResource, handle);
    report("ChangedResource NULL", ChangedResource, NULL);
    report("ChangedResource plain handle", ChangedResource, handle);
    if (GetHandleSize(handle) != 4)
    {
        printf("FAIL: handle changed\n");
        failures++;
    }
    DisposeHandle(handle);
    return failures != 0;
}
