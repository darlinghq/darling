// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: the parentRef output of FSGetCatalogInfo() is the directory the item is in (File Manager reference),
// also when it is the FSRef passed as input, so that walking up from a file reaches the root directory of the volume,
// whose parent ID is fsRtParID.
//
// Build: clang file_manager_parent_ref.c -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static int pathIs(const FSRef *ref, const char *path)
{
    UInt8 buffer[1024];
    return FSRefMakePath(ref, buffer, sizeof(buffer)) == noErr && strcmp((char *) buffer, path) == 0;
}

int main(void)
{
    char template[] = "/private/tmp/file-manager-parent.XXXXXX";
    char file[sizeof(template) + 8];
    FSRef ref, parent, directory;
    FSCatalogInfo info;
    FILE *f;
    int steps;

    if (!mkdtemp(template))
        return 1;
    snprintf(file, sizeof(file), "%s/file", template);
    f = fopen(file, "w");
    if (!f)
        return 1;
    fclose(f);
    if (FSPathMakeRef((const UInt8 *) file, &ref, NULL) != noErr
        || FSPathMakeRef((const UInt8 *) template, &directory, NULL) != noErr)
        return 1;

    report("parent of a file", FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, NULL, &parent) == noErr
        && FSCompareFSRefs(&parent, &directory) == noErr);

    report("parent in place", FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, NULL, &ref) == noErr
        && pathIs(&ref, template));

    for (steps = 0; steps < 10; steps++)
    {
        if (FSGetCatalogInfo(&ref, kFSCatInfoParentDirID, &info, NULL, NULL, &ref) != noErr
            || info.parentDirID == fsRtParID)
            break;
    }
    // directory -> /private/tmp -> /private -> / (whose parent ID ends the walk)
    report("walk to the root", steps == 3 && info.parentDirID == fsRtParID && pathIs(&ref, "/"));

    unlink(file);
    rmdir(template);
    return failures != 0;
}
