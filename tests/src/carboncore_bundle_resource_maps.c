// Copyright (C) 2026 Lubos Dolezel
// Link with CoreFoundation alone. The CFBundle call must load the Resource Manager.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void expect(int condition, const char *description)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", description);
        failures++;
    }
}

static void put16(unsigned char *p, unsigned value)
{
    p[0] = value >> 8;
    p[1] = value;
}

static void put32(unsigned char *p, unsigned value)
{
    put16(p, value >> 16);
    put16(p + 2, value);
}

// Write two TEST records in the Resource Manager file format documented in
// Inside Macintosh, More Macintosh Toolbox, “The Resource File Format”.
static int write_resources(const char *path, unsigned id, const char *duplicate, const char *unique)
{
    unsigned char bytes[384] = {0};
    size_t duplicateLength = strlen(duplicate);
    size_t uniqueLength = strlen(unique);
    size_t dataLength = 8 + duplicateLength + uniqueLength;
    unsigned char *map = bytes + 256 + dataLength;
    const unsigned mapLength = 28 + 10 + 24;

    put32(bytes, 256);
    put32(bytes + 4, 256 + dataLength);
    put32(bytes + 8, dataLength);
    put32(bytes + 12, mapLength);
    put32(bytes + 256, duplicateLength);
    memcpy(bytes + 260, duplicate, duplicateLength);
    put32(bytes + 260 + duplicateLength, uniqueLength);
    memcpy(bytes + 264 + duplicateLength, unique, uniqueLength);
    memcpy(map, bytes, 16);
    put16(map + 24, 28);
    put16(map + 26, mapLength);
    memcpy(map + 30, "TEST", 4);
    put16(map + 34, 1);
    put16(map + 36, 10);
    put16(map + 38, 128);
    put16(map + 40, 0xffff);
    put16(map + 50, id);
    put16(map + 52, 0xffff);
    put32(map + 54, 4 + duplicateLength);

    FILE *file = fopen(path, "wb");
    if (!file)
        return 0;
    size_t total = 256 + dataLength + mapLength;
    int written = fwrite(bytes, 1, total, file) == total;
    return fclose(file) == 0 && written;
}

static char **(*get1Resource)(UInt32, SInt16);
static long (*getHandleSize)(char **);

static int resource_is(SInt16 id, const char *expected)
{
    char **handle = get1Resource(0x54455354, id);
    size_t size = strlen(expected);
    return handle && *handle && getHandleSize(handle) == (long)size && memcmp(*handle, expected, size) == 0;
}

int main(void)
{
    char root[] = "/tmp/cfbundle-resource-maps.XXXXXX";
    if (!mkdtemp(root))
        return 1;

    char bundlePath[PATH_MAX], contents[PATH_MAX], resources[PATH_MAX], english[PATH_MAX];
    char plist[PATH_MAX], global[PATH_MAX], localized[PATH_MAX];
    snprintf(bundlePath, sizeof(bundlePath), "%s/Fixture.bundle", root);
    snprintf(contents, sizeof(contents), "%s/Fixture.bundle/Contents", root);
    snprintf(resources, sizeof(resources), "%s/Fixture.bundle/Contents/Resources", root);
    snprintf(english, sizeof(english), "%s/Fixture.bundle/Contents/Resources/en.lproj", root);
    snprintf(plist, sizeof(plist), "%s/Fixture.bundle/Contents/Info.plist", root);
    snprintf(global, sizeof(global), "%s/Fixture.bundle/Contents/Resources/Fixture.rsrc", root);
    snprintf(localized, sizeof(localized), "%s/Fixture.bundle/Contents/Resources/en.lproj/Localized.rsrc", root);

    CFBundleRef bundle = NULL;
    CFBundleRefNum first = -1, second = -1, globalMap = -1, localizedMap = -1;

    if (mkdir(bundlePath, 0700) || mkdir(contents, 0700) ||
        mkdir(resources, 0700) || mkdir(english, 0700)) {
        expect(0, "create bundle directories");
        goto cleanup;
    }
    FILE *info = fopen(plist, "w");
    if (!info) {
        expect(0, "create Info.plist");
        goto cleanup;
    }
    fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
          "<plist version=\"1.0\"><dict>"
          "<key>CFBundleExecutable</key><string>Fixture</string>"
          "<key>CFBundlePackageType</key><string>BNDL</string>"
          "<key>CFBundleDevelopmentRegion</key><string>en</string>"
          "</dict></plist>", info);
    if (fclose(info) || !write_resources(global, 129, "global", "global-only") ||
        !write_resources(localized, 130, "local", "local-only")) {
        expect(0, "write bundle resources");
        goto cleanup;
    }

    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)bundlePath, strlen(bundlePath), true);
    bundle = url ? CFBundleCreate(NULL, url) : NULL;
    if (url)
        CFRelease(url);
    expect(bundle != NULL, "create the CFBundle");
    if (!bundle)
        goto cleanup;

    first = CFBundleOpenBundleResourceMap(bundle);
    expect(first > 0, "the Core Foundation entry point opens a nonempty bundle");

    void *carbon = dlopen("/System/Library/Frameworks/CoreServices.framework/Frameworks/CarbonCore.framework/CarbonCore",
                          RTLD_LAZY | RTLD_NOLOAD);
    expect(carbon != NULL, "opening a bundle map loads CarbonCore");
    if (!carbon)
        goto cleanup;

    void (*useResFile)(SInt16) = dlsym(carbon, "UseResFile");
    SInt16 (*curResFile)(void) = dlsym(carbon, "CurResFile");
    get1Resource = dlsym(carbon, "Get1Resource");
    getHandleSize = dlsym(carbon, "GetHandleSize");
    if (!useResFile || !curResFile || !get1Resource || !getHandleSize) {
        expect(0, "resolve Resource Manager entry points");
        goto cleanup;
    }

    expect(curResFile() == first, "the combined map is current in CarbonCore");
    expect(resource_is(128, "local"), "localized resource overrides a matching global ID");
    expect(resource_is(129, "global-only"), "global-only resource remains visible");
    expect(resource_is(130, "local-only"), "localized-only resource remains visible");

    second = CFBundleOpenBundleResourceMap(bundle);
    expect(second > 0 && second != first, "repeated opens return distinct references");
    expect(CFBundleOpenBundleResourceFiles(bundle, &globalMap, &localizedMap) == 0 &&
           globalMap > 0 && localizedMap > 0 && globalMap != localizedMap, "open two distinct maps");

    useResFile(globalMap);
    expect(resource_is(128, "global") && resource_is(129, "global-only") && !get1Resource(0x54455354, 130),
           "the separate global map contains only global resources");
    useResFile(localizedMap);
    expect(resource_is(128, "local") && resource_is(130, "local-only") && !get1Resource(0x54455354, 129),
           "the separate localized map contains only localized resources");

    CFBundleCloseBundleResourceMap(bundle, second);
    second = -1;
    useResFile(first);
    expect(resource_is(129, "global-only"), "closing one open leaves the other map usable");

cleanup:
    if (bundle) {
        CFBundleCloseBundleResourceMap(bundle, localizedMap);
        CFBundleCloseBundleResourceMap(bundle, globalMap);
        CFBundleCloseBundleResourceMap(bundle, second);
        CFBundleCloseBundleResourceMap(bundle, first);
        CFRelease(bundle);
    }
    unlink(localized);
    unlink(global);
    unlink(plist);
    rmdir(english);
    rmdir(resources);
    rmdir(contents);
    rmdir(bundlePath);
    rmdir(root);
    if (!failures)
        puts("PASS: CFBundle resource maps");
    return failures != 0;
}
