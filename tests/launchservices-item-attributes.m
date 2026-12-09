// Tests LSCopyItemAttribute / LSCopyItemAttributes for kLSItemExtension and
// kLSItemDisplayName across plain files, .app bundles, extensionless files,
// dotfiles, trailing dots, plain dotted directories, symlinks (distinct and
// dangling), hidden extensions, root /, paramErr, and deleted FSRefs (fnfErr).
#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <unistd.h>

static int failures = 0;

#define CHECK(cond, ...) do { \
    if (!(cond)) { \
        failures++; \
        fprintf(stderr, "FAIL line %d: ", __LINE__); \
        fprintf(stderr, __VA_ARGS__); \
        fputc('\n', stderr); \
    } \
} while (0)

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *tmpDir = [NSTemporaryDirectory() stringByAppendingPathComponent:
                        [NSString stringWithFormat: @"lsinfo-attrs-%d", getpid()]];
    CHECK([fm createDirectoryAtPath: tmpDir withIntermediateDirectories: YES attributes: nil error: nil],
          "create temp dir");

    NSString *txtPath = [tmpDir stringByAppendingPathComponent: @"sample.txt"];
    NSString *noExtPath = [tmpDir stringByAppendingPathComponent: @"README"];
    NSString *dotOnlyPath = [tmpDir stringByAppendingPathComponent: @".hidden"];
    NSString *dotExtPath = [tmpDir stringByAppendingPathComponent: @".hidden.txt"];
    NSString *trailDotPath = [tmpDir stringByAppendingPathComponent: @"file."];
    NSString *plainDirPath = [tmpDir stringByAppendingPathComponent: @"plain.dir"];
    NSString *appPath = [tmpDir stringByAppendingPathComponent: @"Demo.app"];
    NSString *linkPath = [tmpDir stringByAppendingPathComponent: @"alias.linkext"];
    NSString *danglingPath = [tmpDir stringByAppendingPathComponent: @"dangling.dext"];
    NSString *hiddenExtPath = [tmpDir stringByAppendingPathComponent: @"secret.txt"];
    NSString *delPath = [tmpDir stringByAppendingPathComponent: @"deleted.txt"];

    CHECK([fm createFileAtPath: txtPath contents: [NSData data] attributes: nil], "create txt");
    CHECK([fm createFileAtPath: noExtPath contents: [NSData data] attributes: nil], "create noExt");
    CHECK([fm createFileAtPath: dotOnlyPath contents: [NSData data] attributes: nil], "create .hidden");
    CHECK([fm createFileAtPath: dotExtPath contents: [NSData data] attributes: nil], "create .hidden.txt");
    CHECK([fm createFileAtPath: trailDotPath contents: [NSData data] attributes: nil], "create file.");
    CHECK([fm createDirectoryAtPath: plainDirPath withIntermediateDirectories: YES attributes: nil error: nil],
          "create plain.dir");
    CHECK([fm createDirectoryAtPath: appPath withIntermediateDirectories: YES attributes: nil error: nil],
          "create .app dir");
    CHECK(symlink([txtPath fileSystemRepresentation], [linkPath fileSystemRepresentation]) == 0, "create symlink");
    CHECK(symlink("/nonexistent/target.txt", [danglingPath fileSystemRepresentation]) == 0,
          "create dangling symlink");
    CHECK([fm createFileAtPath: hiddenExtPath contents: [NSData data] attributes: nil], "create secret.txt");
    CHECK([fm createFileAtPath: delPath contents: [NSData data] attributes: nil], "create deleted target");

    FSRef txtRef, noExtRef, dotOnlyRef, dotExtRef, trailDotRef, plainDirRef, appRef, linkRef, danglingRef, hiddenRef, delRef, rootRef;
    CHECK(FSPathMakeRef((const UInt8 *)[txtPath fileSystemRepresentation], &txtRef, NULL) == noErr, "txt FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[noExtPath fileSystemRepresentation], &noExtRef, NULL) == noErr, "noExt FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[dotOnlyPath fileSystemRepresentation], &dotOnlyRef, NULL) == noErr, "dotOnly FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[dotExtPath fileSystemRepresentation], &dotExtRef, NULL) == noErr, "dotExt FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[trailDotPath fileSystemRepresentation], &trailDotRef, NULL) == noErr, "trailDot FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[plainDirPath fileSystemRepresentation], &plainDirRef, NULL) == noErr, "plainDir FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[appPath fileSystemRepresentation], &appRef, NULL) == noErr, "app FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[linkPath fileSystemRepresentation], &linkRef, NULL) == noErr, "link FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[danglingPath fileSystemRepresentation], &danglingRef, NULL) == noErr, "dangling FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[hiddenExtPath fileSystemRepresentation], &hiddenRef, NULL) == noErr, "hidden FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)[delPath fileSystemRepresentation], &delRef, NULL) == noErr, "del FSRef");
    CHECK(FSPathMakeRef((const UInt8 *)"/", &rootRef, NULL) == noErr, "root FSRef");

    CFTypeRef val = NULL;
    // 1. Plain .txt file
    CHECK(LSCopyItemAttribute(&txtRef, kLSRolesAll, kLSItemExtension, &val) == noErr, "txt ext status");
    CHECK(val && CFGetTypeID(val) == CFStringGetTypeID() && CFEqual(val, CFSTR("txt")), "txt ext == txt");
    if (val) { CFRelease(val); val = NULL; }
    CHECK(LSCopyItemAttribute(&txtRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr, "txt displayName");
    CHECK(val && CFEqual(val, CFSTR("sample.txt")), "txt displayName == sample.txt");
    if (val) { CFRelease(val); val = NULL; }

    // 2. .app bundle hides .app in displayName, keeps "app" extension
    CHECK(LSCopyItemAttribute(&appRef, kLSRolesAll, kLSItemExtension, &val) == noErr, "app ext status");
    CHECK(val && CFEqual(val, CFSTR("app")), "app ext == app");
    if (val) { CFRelease(val); val = NULL; }
    CHECK(LSCopyItemAttribute(&appRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr, "app displayName");
    CHECK(val && CFEqual(val, CFSTR("Demo")), "app displayName == Demo");
    if (val) { CFRelease(val); val = NULL; }

    // 3. Extensionless, dotfiles, trailing dot, plain dotted directory
    CHECK(LSCopyItemAttribute(&noExtRef, kLSRolesAll, kLSItemExtension, &val) == kLSDataUnavailableErr && val == NULL, "noExt ext");
    CHECK(LSCopyItemAttribute(&noExtRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR("README")), "noExt display");
    if (val) { CFRelease(val); val = NULL; }

    CHECK(LSCopyItemAttribute(&dotOnlyRef, kLSRolesAll, kLSItemExtension, &val) == kLSDataUnavailableErr && val == NULL, ".hidden ext");
    CHECK(LSCopyItemAttribute(&dotOnlyRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR(".hidden")), ".hidden display");
    if (val) { CFRelease(val); val = NULL; }

    CHECK(LSCopyItemAttribute(&dotExtRef, kLSRolesAll, kLSItemExtension, &val) == noErr && val && CFEqual(val, CFSTR("txt")), ".hidden.txt ext");
    if (val) { CFRelease(val); val = NULL; }
    CHECK(LSCopyItemAttribute(&dotExtRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR(".hidden.txt")), ".hidden.txt display");
    if (val) { CFRelease(val); val = NULL; }

    CHECK(LSCopyItemAttribute(&trailDotRef, kLSRolesAll, kLSItemExtension, &val) == kLSDataUnavailableErr && val == NULL, "file. ext");
    CHECK(LSCopyItemAttribute(&trailDotRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR("file.")), "file. display");
    if (val) { CFRelease(val); val = NULL; }

    CHECK(LSCopyItemAttribute(&plainDirRef, kLSRolesAll, kLSItemExtension, &val) == kLSDataUnavailableErr && val == NULL, "plain.dir ext");
    CHECK(LSCopyItemAttribute(&plainDirRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR("plain.dir")), "plain.dir display");
    if (val) { CFRelease(val); val = NULL; }

    // 4. Distinct-extension symlink & dangling symlink
    CHECK(LSCopyItemAttribute(&linkRef, kLSRolesAll, kLSItemExtension, &val) == noErr && val && CFEqual(val, CFSTR("linkext")), "symlink ext == linkext");
    if (val) { CFRelease(val); val = NULL; }
    CHECK(LSCopyItemAttribute(&linkRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR("alias.linkext")), "symlink display");
    if (val) { CFRelease(val); val = NULL; }

    CHECK(LSCopyItemAttribute(&danglingRef, kLSRolesAll, kLSItemExtension, &val) == noErr && val && CFEqual(val, CFSTR("dext")), "dangling ext == dext");
    if (val) { CFRelease(val); val = NULL; }
    CHECK(LSCopyItemAttribute(&danglingRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR("dangling.dext")), "dangling display");
    if (val) { CFRelease(val); val = NULL; }

    // 5. Hidden extension & root /
    CHECK(LSSetExtensionHiddenForRef(&hiddenRef, true) == noErr, "hide extension");
    CHECK(LSCopyItemAttribute(&hiddenRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFEqual(val, CFSTR("secret")), "hidden ext display == secret");
    if (val) { CFRelease(val); val = NULL; }

    CHECK(LSCopyItemAttribute(&rootRef, kLSRolesAll, kLSItemExtension, &val) == kLSDataUnavailableErr && val == NULL, "root ext");
    CHECK(LSCopyItemAttribute(&rootRef, kLSRolesAll, kLSItemDisplayName, &val) == noErr && val && CFGetTypeID(val) == CFStringGetTypeID() && CFStringGetLength((CFStringRef)val) > 0, "root display");
    if (val) { CFRelease(val); val = NULL; }

    // 6. Batch LSCopyItemAttributes (success + failure when one attribute is missing)
    CFStringRef keys[] = { kLSItemExtension, kLSItemDisplayName };
    CFArrayRef keyArray = CFArrayCreate(kCFAllocatorDefault, (const void **)keys, 2, &kCFTypeArrayCallBacks);
    CFDictionaryRef dict = NULL;
    CHECK(LSCopyItemAttributes(&txtRef, kLSRolesAll, keyArray, &dict) == noErr && dict && CFEqual(CFDictionaryGetValue(dict, kLSItemExtension), CFSTR("txt")), "batch ok");
    if (dict) { CFRelease(dict); dict = NULL; }
    CHECK(LSCopyItemAttributes(&noExtRef, kLSRolesAll, keyArray, &dict) == kLSDataUnavailableErr && dict == NULL, "batch fails with dict==NULL on missing ext");
    CFRelease(keyArray);

    // 7. Invalid / NULL arguments (paramErr) & deleted FSRef (fnfErr)
    val = (CFTypeRef)0x1;
    CHECK(LSCopyItemAttribute(NULL, kLSRolesAll, kLSItemExtension, &val) == paramErr && val == NULL, "NULL FSRef");
    val = (CFTypeRef)0x1;
    CHECK(LSCopyItemAttribute(&txtRef, kLSRolesAll, NULL, &val) == paramErr && val == NULL, "NULL attr");
    CHECK(LSCopyItemAttribute(&txtRef, kLSRolesAll, kLSItemExtension, NULL) == paramErr, "NULL outValue");
    val = (CFTypeRef)0x1;
    CHECK(LSCopyItemAttribute(&txtRef, kLSRolesAll, CFSTR("UnknownAttr"), &val) == paramErr && val == NULL, "unknown attr");

    CHECK([fm removeItemAtPath: delPath error: nil], "remove deleted target");
    val = (CFTypeRef)0x1;
    CHECK(LSCopyItemAttribute(&delRef, kLSRolesAll, kLSItemExtension, &val) == fnfErr && val == NULL, "deleted ext -> fnfErr");
    val = (CFTypeRef)0x1;
    CHECK(LSCopyItemAttribute(&delRef, kLSRolesAll, kLSItemDisplayName, &val) == fnfErr && val == NULL, "deleted display -> fnfErr");

    // 8. Direct LSCopyDisplayNameForURL edge cases
    CFStringRef dispName = (CFStringRef)0x1;
    CHECK(LSCopyDisplayNameForURL(NULL, &dispName) == paramErr && dispName == NULL, "LSCopyDisplayNameForURL NULL URL resets outDisplayName");

    NSURL *httpRoot = [NSURL URLWithString: @"http://example.com/"];
    dispName = (CFStringRef)0x1;
    CHECK(LSCopyDisplayNameForURL((CFURLRef)httpRoot, &dispName) == paramErr && dispName == NULL, "LSCopyDisplayNameForURL rejects http://example.com/");

    NSURL *httpApp = [NSURL URLWithString: @"http://example.com/Demo.app"];
    dispName = (CFStringRef)0x1;
    CHECK(LSCopyDisplayNameForURL((CFURLRef)httpApp, &dispName) == paramErr && dispName == NULL, "LSCopyDisplayNameForURL rejects http://example.com/Demo.app");

    NSURL *appSlashURL = [NSURL fileURLWithPath: [appPath stringByAppendingString: @"//"] isDirectory: YES];
    dispName = NULL;
    CHECK(LSCopyDisplayNameForURL((CFURLRef)appSlashURL, &dispName) == noErr && dispName && CFEqual(dispName, CFSTR("Demo")), "LSCopyDisplayNameForURL strips trailing slashes on Demo.app//");
    if (dispName) { CFRelease(dispName); dispName = NULL; }

    [fm removeItemAtPath: tmpDir error: nil];
    [pool drain];
    puts(failures ? "FAIL" : "PASS");
    return failures != 0;
}
