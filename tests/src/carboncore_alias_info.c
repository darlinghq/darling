// Copyright (C) 2026 Lubos Dolezel
//
// Guest test (i386): GetAliasInfo() gives the name of the target and of its volume, empty names for the rest (as
// observed on macOS 10.14.4), and MatchAlias() finds the target of an alias (Alias Manager reference).
//
// Build: clang -arch i386 carboncore_alias_info.c -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static int isName(AliasHandle alias, AliasInfoType index, const char *expected)
{
    Str63 name = { 0 };

    return GetAliasInfo(alias, index, name) == noErr && name[0] == strlen(expected)
        && memcmp(name + 1, expected, name[0]) == 0;
}

int main(void)
{
    char path[] = "/private/tmp/alias-info.XXXXXX";
    int fd = mkstemp(path);
    FSRef ref;
    FSSpec spec, found[1];
    AliasHandle alias = NULL;
    Str63 untouched = { 2, 'z', 'z' };
    short count = 1;
    Boolean update = true;

    if (fd < 0)
        return 1;
    close(fd);
    if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr || FSNewAlias(NULL, &ref, &alias) != noErr
        || FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) != noErr)
        return 1;

    report("alias name", isName(alias, asiAliasName, strrchr(path, '/') + 1));
    Str63 volume;
    report("volume name", GetAliasInfo(alias, asiVolumeName, volume) == noErr && volume[0] > 0);
    report("parent name", isName(alias, asiParentName, ""));
    report("zone name", isName(alias, asiZoneName, ""));
    report("bad index", GetAliasInfo(alias, asiZoneName - 1, untouched) == paramErr && untouched[0] == 2);
    report("no alias", GetAliasInfo(NULL, asiAliasName, untouched) == paramErr);
    report("match", MatchAlias(NULL, kARMSearch, alias, &count, found, &update, NULL, NULL) == noErr && count == 1
        && found[0].parID == spec.parID && memcmp(found[0].name, spec.name, spec.name[0] + 1) == 0);
    unlink(path);
    count = 1;
    report("match gone", MatchAliasNoUI(NULL, kARMSearch, alias, &count, found, &update, NULL, NULL) == fnfErr
        && count == 0);
    DisposeHandle((Handle) alias);
    return failures != 0;
}
