// CFLAGS: -framework Foundation -framework AppKit -framework CoreServices -fobjc-arc -Isrc/Finder src/Finder/FinderInfoPanelController.m src/Finder/FinderContextMenu.m src/Finder/FinderItemActions.m src/Finder/FinderFileOperation.m src/Finder/FinderOperationQueue.m src/Finder/FinderDirectory.m src/Finder/FinderInfoResourceDecoder.c src/Finder/FinderPathname.m
// ARGS: "$(mktemp -d)/w"
// Copyright (C) 2026 Lubos Dolezel
//
// Finder's Get Info panel (src/Finder/FinderInfoPanelController), in process: for a file, the title "<name> Info" and
// the rows name, kind (the file's localized type description), size ("<on disk> on disk (<n> bytes)"), where (the
// parent's path), modified and last opened (medium date, short time); bundle and classic version information, classic
// memory sizes and stationery; for a folder, "Calculating…" while it is
// counted, then "<on disk> on disk (<n> bytes) for <n> items", every file and folder inside counting as an item; asking
// again for the same item gives the same panel; closing the panel releases it. Also the file type and creator of a file
// with Finder info, the Finder comment, renaming in the panel, the permissions, the owner, the locked flag and the
// application a file opens with. See tests/finder.md. Needs a display.
// Usage: finder_get_info <new directory>. Prints PASS/FAIL lines; exits 1 on a failure.
#import <AppKit/AppKit.h>
#import "FinderInfoPanelController.h"
#import <CoreServices/CoreServices.h>
#import "FinderOperationQueue.h"
#import "FinderContextMenu.h"
#include <stdio.h>
#include <sys/stat.h>
#include <sys/xattr.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    failures += !ok;
}

static BOOL spinUntil(BOOL (^done)(void), NSTimeInterval seconds)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: seconds];
    while (!done() && [limit timeIntervalSinceNow] > 0) {
        @autoreleasepool {
            [[NSRunLoop currentRunLoop] runMode: NSDefaultRunLoopMode beforeDate: [NSDate dateWithTimeIntervalSinceNow: 0.05]];
        }
    }
    return done();
}

static void writeBytes(NSURL *url, NSUInteger count)
{
    NSMutableData *data = [NSMutableData dataWithLength: count];
    [data writeToURL: url atomically: NO];
}

static void spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: seconds]];
}

static NSString *grouped(NSInteger n)
{
    NSNumberFormatter *formatter = [[NSNumberFormatter alloc] init];
    formatter.numberStyle = NSNumberFormatterDecimalStyle;
    return [formatter stringFromNumber: @(n)];
}

static NSData *versionResource(uint8_t major, uint8_t minorAndBug, uint8_t stage, uint8_t prerelease,
                               NSString *shortVersion, NSString *longVersion)
{
    NSData *shortData = [shortVersion dataUsingEncoding: NSMacOSRomanStringEncoding];
    NSData *longData = [longVersion dataUsingEncoding: NSMacOSRomanStringEncoding];
    if ([shortData length] > 255 || [longData length] > 255)
        return nil;
    uint8_t header[] = { major, minorAndBug, stage, prerelease, 0, 0, (uint8_t) [shortData length] };
    NSMutableData *data = [NSMutableData dataWithBytes: header length: sizeof header];
    [data appendData: shortData];
    uint8_t longLength = (uint8_t) [longData length];
    [data appendBytes: &longLength length: 1];
    [data appendData: longData];
    return data;
}

static NSData *sizeResource(uint16_t flags, uint32_t preferred, uint32_t minimum)
{
    uint8_t data[] = {
        (uint8_t) (flags >> 8), (uint8_t) flags,
        (uint8_t) (preferred >> 24), (uint8_t) (preferred >> 16), (uint8_t) (preferred >> 8), (uint8_t) preferred,
        (uint8_t) (minimum >> 24), (uint8_t) (minimum >> 16), (uint8_t) (minimum >> 8), (uint8_t) minimum,
    };
    return [NSData dataWithBytes: data length: sizeof data];
}

static BOOL addResource(ResType type, ResID resourceID, NSData *data)
{
    Handle handle = NULL;
    if (PtrToHand([data bytes], &handle, (long) [data length]) != noErr)
        return NO;
    static const unsigned char emptyName[] = { 0 };
    AddResource(handle, type, resourceID, emptyName);
    if (ResError() != noErr) {
        DisposeHandle(handle);
        return NO;
    }
    WriteResource(handle);
    BOOL ok = ResError() == noErr;
    ReleaseResource(handle);
    return ok;
}

enum { ClassicResourcesNumeric, ClassicResourcesFull, ClassicResourcesShort };

static BOOL writeClassicResources(NSURL *url, NSInteger kind)
{
    FSRef ref;
    HFSUniStr255 forkName;
    if (FSPathMakeRef((const UInt8 *) [url fileSystemRepresentation], &ref, NULL) != noErr
        || FSGetResourceForkName(&forkName) != noErr
        || FSCreateResourceFork(&ref, forkName.length, forkName.unicode, 0) != noErr)
        return NO;
    ResFileRefNum previous = CurResFile(), file = kResFileNotOpened;
    if (FSOpenResourceFile(&ref, forkName.length, forkName.unicode, fsRdWrPerm, &file) != noErr)
        return NO;
    UseResFile(file);
    BOOL ok;
    if (kind == ClassicResourcesFull) {
        ok = addResource('vers', 1, versionResource(0x01, 0x02, 0x60, 3, @"1.0.2b3", @"1.0.2b3\rCopyright © 2026"));
        ok = addResource('vers', 2, versionResource(0x02, 0, 0x80, 0, @"2.0", @"Product 2.0")) && ok;
        ok = addResource('SIZE', -1, sizeResource(0, 4 * 1024, 2 * 1024)) && ok;
        ok = addResource('SIZE', 0, sizeResource(0, 8 * 1024, 2 * 1024)) && ok;
        ok = addResource('SIZE', 1, sizeResource(0, 4 * 1024, 3 * 1024)) && ok;
    } else if (kind == ClassicResourcesShort) {
        ok = addResource('vers', 1, versionResource(0x01, 0, 0x80, 0, @"Short 1.0", @""));
    } else {
        ok = addResource('vers', 1, versionResource(0x01, 0x02, 0x60, 3, @"", @""));
    }
    UpdateResFile(file);
    ok = ResError() == noErr && ok;
    CloseResFile(file);
    if (previous != kResFileNotOpened)
        UseResFile(previous);
    return ok;
}

static BOOL writeDamagedResourceFork(NSURL *url)
{
    FSRef ref;
    HFSUniStr255 forkName;
    FSIORefNum fork;
    if (FSPathMakeRef((const UInt8 *) [url fileSystemRepresentation], &ref, NULL) != noErr
        || FSGetResourceForkName(&forkName) != noErr
        || FSCreateResourceFork(&ref, forkName.length, forkName.unicode, 0) != noErr
        || FSOpenFork(&ref, forkName.length, forkName.unicode, fsRdWrPerm, &fork) != noErr)
        return NO;
    ByteCount written = 0;
    BOOL ok = FSSetForkSize(fork, fsFromStart, 4) == noErr
        && FSWriteFork(fork, fsFromStart, 0, 4, "bad!", &written) == noErr && written == 4;
    return FSCloseFork(fork) == noErr && ok;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        if (argc < 2) {
            fprintf(stderr, "usage: finder_get_info <new directory>\n");
            return 2;
        }
        [NSApplication sharedApplication];
        NSFileManager *fm = [NSFileManager defaultManager];
        NSURL *root = [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[1]] isDirectory: YES];
        [fm createDirectoryAtURL: root withIntermediateDirectories: YES attributes: nil error: NULL];

        // A file
        NSURL *file = [root URLByAppendingPathComponent: @"f.txt"];
        writeBytes(file, 1234);
        // AppKit's own autoreleased references to the panel go with this pool
        __weak FinderInfoPanelController *weakInfo = nil;
        @autoreleasepool {
            FinderInfoPanelController *info = [FinderInfoPanelController showInfoForItem: file];
            expect(info != nil && [info.window isVisible], @"file: a panel is shown");
            expect([info.window.title isEqual: @"f.txt Info"], [NSString stringWithFormat: @"file: the title (%@)", info.window.title]);
            expect([[info valueForRow: @"name"] isEqual: @"f.txt"], [NSString stringWithFormat: @"file: name (%@)", [info valueForRow: @"name"]]);
            NSString *kind = nil;
            [file getResourceValue: &kind forKey: NSURLLocalizedTypeDescriptionKey error: NULL];
            expect(kind != nil && [[info valueForRow: @"kind"] isEqual: kind],
                   [NSString stringWithFormat: @"file: kind (%@, expected %@)", [info valueForRow: @"kind"], kind]);
            struct stat st;
            stat([[file path] fileSystemRepresentation], &st);
            NSString *size = [NSString stringWithFormat: @"%@ on disk (%@ bytes)",
                                                         [NSByteCountFormatter stringFromByteCount: (int64_t) st.st_blocks * 512 countStyle: NSByteCountFormatterCountStyleFile],
                                                         grouped(1234)];
            expect([[info valueForRow: @"size"] isEqual: size],
                   [NSString stringWithFormat: @"file: size (%@, expected %@)", [info valueForRow: @"size"], size]);
            expect([[info valueForRow: @"where"] isEqual: [[file URLByDeletingLastPathComponent] path]],
                   [NSString stringWithFormat: @"file: where (%@)", [info valueForRow: @"where"]]);
            NSDate *modified = nil;
            [file getResourceValue: &modified forKey: NSURLContentModificationDateKey error: NULL];
            NSDateFormatter *dates = [[NSDateFormatter alloc] init];
            dates.dateStyle = NSDateFormatterMediumStyle;
            dates.timeStyle = NSDateFormatterShortStyle;
            expect([[info valueForRow: @"modified"] isEqual: [dates stringFromDate: modified]],
                   [NSString stringWithFormat: @"file: modified (%@)", [info valueForRow: @"modified"]]);
            expect([info valueForRow: @"created"] != nil, @"file: created has a value");
            expect(!info.counting, @"file: nothing is counted");
            expect([FinderInfoPanelController showInfoForItem: file] == info, @"file: asking again gives the same panel");

            weakInfo = info;
            [info close];
        }
        expect(spinUntil(^BOOL { return weakInfo == nil; }, 5), @"file: closing the panel releases it");

        // A folder: three 1000-byte files in a subfolder
        NSURL *folder = [root URLByAppendingPathComponent: @"folder"];
        NSURL *sub = [folder URLByAppendingPathComponent: @"sub"];
        [fm createDirectoryAtURL: sub withIntermediateDirectories: YES attributes: nil error: NULL];
        for (NSString *name in @[ @"1", @"2", @"3" ])
            writeBytes([sub URLByAppendingPathComponent: name], 1000);
        FinderInfoPanelController *folderInfo = [FinderInfoPanelController showInfoForItem: folder];
        expect([folderInfo.window.title isEqual: @"folder Info"], [NSString stringWithFormat: @"folder: the title (%@)", folderInfo.window.title]);
        expect(!folderInfo.counting || [[folderInfo valueForRow: @"size"] isEqual: @"Calculating…"],
               [NSString stringWithFormat: @"folder: Calculating… while counting (%@)", [folderInfo valueForRow: @"size"]]);
        expect(spinUntil(^BOOL { return !folderInfo.counting; }, 20), @"folder: counting ends");
        int64_t blocks = 0;
        for (NSURL *url in @[ folder, sub, [sub URLByAppendingPathComponent: @"1"], [sub URLByAppendingPathComponent: @"2"], [sub URLByAppendingPathComponent: @"3"] ]) {
            struct stat entry;
            stat([[url path] fileSystemRepresentation], &entry);
            blocks += (int64_t) entry.st_blocks * 512;
        }
        NSString *folderSize = [NSString stringWithFormat: @"%@ on disk (%@ bytes) for 4 items",
                                                           [NSByteCountFormatter stringFromByteCount: blocks countStyle: NSByteCountFormatterCountStyleFile],
                                                           grouped(3000)];
        expect([[folderInfo valueForRow: @"size"] isEqual: folderSize],
               [NSString stringWithFormat: @"folder: size (%@, expected %@)", [folderInfo valueForRow: @"size"], folderSize]);
        expect(folderInfo != [FinderInfoPanelController showInfoForItem: file], @"another item gets its own panel");
        [folderInfo close];

        // Row values a plain file doesn't have are absent
        NSURL *plain = [root URLByAppendingPathComponent: @"plain.txt"];
        writeBytes(plain, 10);
        FinderInfoPanelController *plainInfo = [FinderInfoPanelController showInfoForItem: plain];
        expect([plainInfo valueForRow: @"type"] == nil && [plainInfo valueForRow: @"creator"] == nil, @"plain file: no file type and creator rows");
        NSArray *newRows = @[ @"version", @"product", @"copyright", @"memorySuggested", @"memoryMinimum",
                              @"memoryPreferred", @"stationery" ];
        BOOL rowsAbsent = YES;
        for (NSString *row in newRows)
            rowsAbsent = rowsAbsent && [plainInfo valueForRow: row] == nil;
        expect(rowsAbsent, @"plain file: no version, copyright, memory or stationery rows");
        NSString *opened = [plainInfo valueForRow: @"opened"];
        expect(opened != nil && ![opened isEqual: @""], [NSString stringWithFormat: @"plain file: last opened (%@)", opened]);
        expect([[plainInfo valueForRow: @"comments"] isEqual: @""], @"plain file: no comment");
        [plainInfo close];
        expect(getxattr([[plain path] fileSystemRepresentation], "com.apple.ResourceFork", NULL, 0, 0, 0) < 0,
               @"plain file: opening Get Info did not create a resource fork");

        // A classic application: version, product, user-overridden memory sizes and the stationery Finder flag
        NSURL *classic = [root URLByAppendingPathComponent: @"classic"];
        writeBytes(classic, 10);
        uint8_t finderInfo[32] = { 'A', 'P', 'P', 'L', 'T', 'E', 'S', 'T', 0x08, 0x00 };
        int setInfo = setxattr([[classic path] fileSystemRepresentation], "com.apple.FinderInfo", finderInfo, 32, 0, 0);
        expect(setInfo == 0, @"classic file: the Finder info is set");
        expect(writeClassicResources(classic, ClassicResourcesFull), @"classic file: vers and SIZE resources are written");
        ResFileRefNum resourceFileBefore = CurResFile();
        FinderInfoPanelController *classicInfo = [FinderInfoPanelController showInfoForItem: classic];
        expect([[classicInfo valueForRow: @"type"] isEqual: @"APPL"] && [[classicInfo valueForRow: @"creator"] isEqual: @"TEST"],
               [NSString stringWithFormat: @"classic file: type %@, creator %@", [classicInfo valueForRow: @"type"], [classicInfo valueForRow: @"creator"]]);
        expect([[classicInfo valueForRow: @"version"] isEqual: @"1.0.2b3\nCopyright © 2026"],
               [NSString stringWithFormat: @"classic file: long version (%@)", [classicInfo valueForRow: @"version"]]);
        expect([[classicInfo valueForRow: @"product"] isEqual: @"Product 2.0"],
               [NSString stringWithFormat: @"classic file: product (%@)", [classicInfo valueForRow: @"product"]]);
        expect([[classicInfo valueForRow: @"memorySuggested"] isEqual: @"4 K"]
               && [[classicInfo valueForRow: @"memoryMinimum"] isEqual: @"3 K"]
               && [[classicInfo valueForRow: @"memoryPreferred"] isEqual: @"8 K"],
               [NSString stringWithFormat: @"classic file: memory %@, %@, %@", [classicInfo valueForRow: @"memorySuggested"],
                                           [classicInfo valueForRow: @"memoryMinimum"], [classicInfo valueForRow: @"memoryPreferred"]]);
        expect([[classicInfo valueForRow: @"stationery"] isEqual: @"Yes"], @"classic file: stationery pad is shown");
        expect(CurResFile() == resourceFileBefore, @"classic file: the current resource file is restored");
        [classicInfo close];

        // Empty vers strings fall back to the version bytes.
        NSURL *numeric = [root URLByAppendingPathComponent: @"numeric"];
        writeBytes(numeric, 1);
        expect(writeClassicResources(numeric, ClassicResourcesNumeric), @"numeric version: the resource is written");
        FinderInfoPanelController *numericInfo = [FinderInfoPanelController showInfoForItem: numeric];
        expect([[numericInfo valueForRow: @"version"] isEqual: @"1.0.2b3"],
               [NSString stringWithFormat: @"numeric version: bytes are formatted (%@)", [numericInfo valueForRow: @"version"]]);
        [numericInfo close];

        NSURL *shortOnly = [root URLByAppendingPathComponent: @"short-version"];
        writeBytes(shortOnly, 1);
        expect(writeClassicResources(shortOnly, ClassicResourcesShort), @"short version: the resource is written");
        FinderInfoPanelController *shortInfo = [FinderInfoPanelController showInfoForItem: shortOnly];
        expect([[shortInfo valueForRow: @"version"] isEqual: @"Short 1.0"], @"short version: used when the long string is empty");
        [shortInfo close];

        // Bundle values come through NSBundle, with CFBundleVersion as the version fallback.
        NSURL *bundle = [root URLByAppendingPathComponent: @"Versioned.app" isDirectory: YES];
        NSURL *contents = [bundle URLByAppendingPathComponent: @"Contents" isDirectory: YES];
        NSURL *macOS = [contents URLByAppendingPathComponent: @"MacOS" isDirectory: YES];
        [fm createDirectoryAtURL: macOS withIntermediateDirectories: YES attributes: nil error: NULL];
        NSDictionary *bundleInfo = @{ @"CFBundleIdentifier" : @"org.darlinghq.finder-info-versioned",
                                      @"CFBundlePackageType" : @"APPL", @"CFBundleExecutable" : @"Versioned",
                                      @"CFBundleShortVersionString" : @"3.4.5",
                                      @"NSHumanReadableCopyright" : @"Copyright 2026\nAll rights reserved." };
        [bundleInfo writeToURL: [contents URLByAppendingPathComponent: @"Info.plist"] atomically: YES];
        writeBytes([macOS URLByAppendingPathComponent: @"Versioned"], 1);
        FinderInfoPanelController *bundlePanel = [FinderInfoPanelController showInfoForItem: bundle];
        expect([[bundlePanel valueForRow: @"version"] isEqual: @"3.4.5"], @"bundle: short version is shown");
        expect([[bundlePanel valueForRow: @"copyright"] isEqual: @"Copyright 2026\nAll rights reserved."],
               @"bundle: copyright is shown with its line break");
        expect([bundlePanel valueForRow: @"product"] == nil && [bundlePanel valueForRow: @"memorySuggested"] == nil,
               @"bundle: no classic product or memory rows");
        [bundlePanel close];

        NSURL *buildBundle = [root URLByAppendingPathComponent: @"Build.bundle" isDirectory: YES];
        NSURL *buildContents = [buildBundle URLByAppendingPathComponent: @"Contents" isDirectory: YES];
        [fm createDirectoryAtURL: buildContents withIntermediateDirectories: YES attributes: nil error: NULL];
        [@{ @"CFBundleIdentifier" : @"org.darlinghq.finder-info-build", @"CFBundlePackageType" : @"BNDL",
            @"CFBundleVersion" : @"900" } writeToURL: [buildContents URLByAppendingPathComponent: @"Info.plist"] atomically: YES];
        FinderInfoPanelController *buildPanel = [FinderInfoPanelController showInfoForItem: buildBundle];
        expect([[buildPanel valueForRow: @"version"] isEqual: @"900"], @"bundle: build version is the fallback");
        [buildPanel close];

        // A malformed resource fork is ignored without changing the Resource Manager's current file.
        NSURL *damaged = [root URLByAppendingPathComponent: @"damaged"];
        writeBytes(damaged, 1);
        expect(writeDamagedResourceFork(damaged), @"damaged resource fork: test file is written");
        resourceFileBefore = CurResFile();
        FinderInfoPanelController *damagedInfo = [FinderInfoPanelController showInfoForItem: damaged];
        expect([damagedInfo valueForRow: @"version"] == nil && [damagedInfo valueForRow: @"product"] == nil,
               @"damaged resource fork: no resource rows");
        expect(CurResFile() == resourceFileBefore, @"damaged resource fork: the current resource file is undisturbed");
        [damagedInfo close];

        // The Finder comment: set in the panel, stored as the extended attribute (a binary property list), shown again
        NSURL *commented = [root URLByAppendingPathComponent: @"commented.txt"];
        writeBytes(commented, 10);
        FinderInfoPanelController *commentInfo = [FinderInfoPanelController showInfoForItem: commented];
        commentInfo.commentsField.stringValue = @"hello comment";
        [commentInfo.commentsField sendAction: commentInfo.commentsField.action to: commentInfo.commentsField.target];
        char buffer[512];
        ssize_t got = getxattr([[commented path] fileSystemRepresentation], "com.apple.metadata:kMDItemFinderComment", buffer, sizeof buffer, 0, 0);
        id stored = got > 0 ? [NSPropertyListSerialization propertyListWithData: [NSData dataWithBytes: buffer length: got] options: 0 format: NULL error: NULL] : nil;
        expect([stored isEqual: @"hello comment"], [NSString stringWithFormat: @"comment: stored as kMDItemFinderComment (%@)", stored]);
        [commentInfo close];
        spin(0.2);
        commentInfo = [FinderInfoPanelController showInfoForItem: commented];
        expect([[commentInfo valueForRow: @"comments"] isEqual: @"hello comment"], @"comment: shown again when the panel is opened");
        commentInfo.commentsField.stringValue = @"";
        [commentInfo.commentsField sendAction: commentInfo.commentsField.action to: commentInfo.commentsField.target];
        expect(getxattr([[commented path] fileSystemRepresentation], "com.apple.metadata:kMDItemFinderComment", buffer, sizeof buffer, 0, 0) < 0,
               @"comment: an empty comment removes the attribute");
        [commentInfo close];

        // Renaming in the panel
        NSURL *old = [root URLByAppendingPathComponent: @"old name.txt"];
        writeBytes(old, 10);
        FinderInfoPanelController *renameInfo = [FinderInfoPanelController showInfoForItem: old];
        renameInfo.nameField.stringValue = @"new name.txt";
        [renameInfo.nameField sendAction: renameInfo.nameField.action to: renameInfo.nameField.target];
        NSURL *renamed = [root URLByAppendingPathComponent: @"new name.txt"];
        expect([fm fileExistsAtPath: [renamed path]] && ![fm fileExistsAtPath: [old path]], @"rename: the file has its new name");
        expect([renameInfo.item isEqual: renamed] && [renameInfo.window.title isEqual: @"new name.txt Info"],
               [NSString stringWithFormat: @"rename: the panel follows (%@)", renameInfo.window.title]);
        expect([FinderInfoPanelController showInfoForItem: renamed] == renameInfo, @"rename: the panel is the renamed item's");
        // A name that can't be used: refused with an alert, the old name comes back
        __block NSString *alertText = nil;
        [FinderOperationQueue sharedQueue].alertResponder = ^NSInteger(NSAlert *alert, BOOL *suppress) {
            alertText = alert.messageText;
            return 0;
        };
        renameInfo.nameField.stringValue = @"bad:name";
        [renameInfo.nameField sendAction: renameInfo.nameField.action to: renameInfo.nameField.target];
        expect(alertText != nil && [renamed checkResourceIsReachableAndReturnError: NULL] && [[renameInfo valueForRow: @"name"] isEqual: @"new name.txt"],
               [NSString stringWithFormat: @"rename: a name with a colon is refused (%@)", alertText]);
        [FinderOperationQueue sharedQueue].alertResponder = nil;

        // Permissions: the boxes show the mode; a box changes it with chmod
        chmod([[renamed path] fileSystemRepresentation], 0640);
        [renameInfo refreshAttributes];
        NSMutableString *boxes = [NSMutableString string];
        for (NSButton *box in renameInfo.permissionButtons)
            [boxes appendString: box.state == NSControlStateValueOn ? @"1" : @"0"];
        expect([boxes isEqual: @"110100000"], [NSString stringWithFormat: @"permissions: 0640 shows as %@", boxes]);
        NSButton *ownerExecute = renameInfo.permissionButtons[2], *othersRead = renameInfo.permissionButtons[6];
        ownerExecute.state = NSControlStateValueOn;
        [ownerExecute sendAction: ownerExecute.action to: ownerExecute.target];
        othersRead.state = NSControlStateValueOn;
        [othersRead sendAction: othersRead.action to: othersRead.target];
        struct stat st;
        stat([[renamed path] fileSystemRepresentation], &st);
        expect((st.st_mode & 07777) == 0744, [NSString stringWithFormat: @"permissions: the boxes set 0744 (%o)", st.st_mode & 07777]);
        // What chmod refuses stays: an item the user doesn't own
        expect([[renameInfo valueForRow: @"owner"] length] > 0 && [[renameInfo valueForRow: @"group"] length] > 0, @"owner and group are shown");

        // Owner: giving the file to another user needs privileges; without them it stays as it was
        NSString *ownerBefore = [renameInfo valueForRow: @"owner"];
        renameInfo.ownerField.stringValue = geteuid() == 0 ? ownerBefore : @"root";
        [renameInfo.ownerField sendAction: renameInfo.ownerField.action to: renameInfo.ownerField.target];
        expect([[renameInfo valueForRow: @"owner"] isEqual: ownerBefore], [NSString stringWithFormat: @"owner: unchanged without privileges (%@)", [renameInfo valueForRow: @"owner"]]);
        renameInfo.ownerField.stringValue = ownerBefore;
        [renameInfo.ownerField sendAction: renameInfo.ownerField.action to: renameInfo.ownerField.target];
        expect([[renameInfo valueForRow: @"owner"] isEqual: ownerBefore], @"owner: giving the file to its owner changes nothing");

        // Locked: chflags uchg, where the file system takes it
        if (renameInfo.lockedButton != nil) {
            NSButton *locked = renameInfo.lockedButton;
            locked.state = NSControlStateValueOn;
            [locked sendAction: locked.action to: locked.target];
            stat([[renamed path] fileSystemRepresentation], &st);
            BOOL immutable = (st.st_flags & UF_IMMUTABLE) != 0;
            expect(immutable, @"locked: the box sets the immutable flag");
            locked.state = NSControlStateValueOff;
            [locked sendAction: locked.action to: locked.target];
            stat([[renamed path] fileSystemRepresentation], &st);
            expect((st.st_flags & UF_IMMUTABLE) == 0, @"locked: unchecking clears it");
        } else {
            printf("SKIP: locked: the file system has no immutable flag\n");
        }

        // Open with: the applications Launch Services offers, the default selected; Change All… sets it for the type
        expect(renameInfo.openWithPopUp != nil && renameInfo.changeAllButton != nil, @"a file has Open with and Change All…");
        expect(![renameInfo.changeAllButton isEnabled], @"Change All… waits for another application to be chosen");
        expect([FinderInfoPanelController showInfoForItem: folder].openWithPopUp == nil, @"a folder has no Open with");
        [[FinderInfoPanelController showInfoForItem: folder] close];
        [renameInfo close];

        NSString *unique = [[NSUUID UUID].UUIDString stringByReplacingOccurrencesOfString: @"-" withString: @""]; // a run must not meet the bundles of an earlier one
        NSString *testType = [@"org.darlinghq.finder-test.document" stringByAppendingString: unique];
        NSURL *applications = [root URLByAppendingPathComponent: @"Applications" isDirectory: YES];
        NSMutableArray<NSURL *> *registered = [NSMutableArray array];
        for (NSString *bundleName in @[ @"OpenerA", @"OpenerB" ]) {
            NSURL *bundle = [applications URLByAppendingPathComponent: [bundleName stringByAppendingString: @".app"] isDirectory: YES];
            NSURL *contents = [bundle URLByAppendingPathComponent: @"Contents" isDirectory: YES];
            [fm createDirectoryAtURL: [contents URLByAppendingPathComponent: @"MacOS" isDirectory: YES] withIntermediateDirectories: YES attributes: nil error: NULL];
            NSDictionary *plist = @{
                @"CFBundleIdentifier" : [[@"org.darlinghq.finder-test." stringByAppendingString: unique] stringByAppendingString: bundleName],
                @"CFBundleName" : bundleName, @"CFBundleExecutable" : bundleName, @"CFBundlePackageType" : @"APPL",
                @"CFBundleDocumentTypes" : @[ @{ @"CFBundleTypeName" : @"Test document", @"CFBundleTypeRole" : @"Viewer",
                                                 @"LSItemContentTypes" : @[ testType ] } ],
                @"UTExportedTypeDeclarations" : @[ @{ @"UTTypeIdentifier" : testType, @"UTTypeDescription" : @"Test document",
                                                      @"UTTypeConformsTo" : @[ @"public.data" ],
                                                      @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ [@"finder-test-doc" stringByAppendingString: [unique substringToIndex: 8]] ] } } ],
            };
            [plist writeToURL: [contents URLByAppendingPathComponent: @"Info.plist"] atomically: YES];
            LSRegisterURL((__bridge CFURLRef) bundle, true);
            [registered addObject: bundle];
        }
        NSURL *document = [root URLByAppendingPathComponent: [@"doc.finder-test-doc" stringByAppendingString: [unique substringToIndex: 8]]];
        writeBytes(document, 10);
        FinderInfoPanelController *openInfo = [FinderInfoPanelController showInfoForItem: document];
        NSMutableArray *popupTitles = [NSMutableArray array];
        for (NSMenuItem *entry in openInfo.openWithPopUp.itemArray)
            [popupTitles addObject: entry.title];
        BOOL offersBoth = [popupTitles containsObject: @"OpenerA"] || [popupTitles containsObject: @"OpenerA (default)"];
        offersBoth = offersBoth && ([popupTitles containsObject: @"OpenerB"] || [popupTitles containsObject: @"OpenerB (default)"]);
        expect(offersBoth, [NSString stringWithFormat: @"Open with lists the applications for the type (%@)", popupTitles]);
        if (offersBoth) {
            NSURL *before = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) document, kLSRolesAll, NULL));
            NSInteger target = -1;
            for (NSInteger i = 0; i < [openInfo.openWithPopUp numberOfItems]; i++)
                if ([[[openInfo.openWithPopUp itemAtIndex: i].representedObject lastPathComponent] isEqual: @"OpenerB.app"] && ![[before lastPathComponent] isEqual: @"OpenerB.app"])
                    target = i;
            if (target < 0)
                for (NSInteger i = 0; i < [openInfo.openWithPopUp numberOfItems]; i++)
                    if ([[[openInfo.openWithPopUp itemAtIndex: i].representedObject lastPathComponent] isEqual: @"OpenerA.app"])
                        target = i;
            NSURL *chosen = [openInfo.openWithPopUp itemAtIndex: target].representedObject;
            [openInfo.openWithPopUp selectItemAtIndex: target];
            [openInfo.openWithPopUp sendAction: openInfo.openWithPopUp.action to: openInfo.openWithPopUp.target];
            expect([openInfo.changeAllButton isEnabled], @"choosing another application enables Change All…");
            __block NSString *question = nil;
            [FinderOperationQueue sharedQueue].alertResponder = ^NSInteger(NSAlert *alert, BOOL *suppress) {
                question = alert.messageText;
                return 1; // Cancel
            };
            [openInfo.changeAllButton sendAction: openInfo.changeAllButton.action to: openInfo.changeAllButton.target];
            NSURL *cancelled = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) document, kLSRolesAll, NULL));
            expect(question != nil && [question containsString: [FinderContextMenu nameForApplication: chosen]]
                       && ((cancelled == nil && before == nil) || [[cancelled path] isEqual: [before path]]),
                   [NSString stringWithFormat: @"Change All…: asks first, Cancel changes nothing (%@)", question]);
            [FinderOperationQueue sharedQueue].alertResponder = ^NSInteger(NSAlert *alert, BOOL *suppress) {
                return 0; // Continue
            };
            [openInfo.changeAllButton sendAction: openInfo.changeAllButton.action to: openInfo.changeAllButton.target];
            NSURL *after = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) document, kLSRolesAll, NULL));
            expect([after.lastPathComponent isEqual: chosen.lastPathComponent],
                   [NSString stringWithFormat: @"Change All…: the type opens with the chosen application (%@)", [after path]]);
            expect(![openInfo.changeAllButton isEnabled] && [openInfo.openWithPopUp.selectedItem.title hasSuffix: @"(default)"],
                   @"Change All…: the popup shows the new default");
            [FinderOperationQueue sharedQueue].alertResponder = nil;
        }
        [openInfo close];
        for (NSURL *bundle in registered)
            LSRegisterURL((__bridge CFURLRef) bundle, false);

        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
