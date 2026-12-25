// CFLAGS: -framework Foundation -fobjc-arc -Isrc/ArchiveUtility -Isrc/external/unar/XADMaster src/ArchiveUtility/AUExpander.m -F/System/Library/PrivateFrameworks -framework XADMaster
// ARGS: tests/archive-utility-fixtures tests/unar-fixtures "$(mktemp -d)/e"
// Copyright (C) 2026 Lubos Dolezel
//
// Archive Utility's expander (src/ArchiveUtility/AUExpander), in process: how an archive is expanded next to itself.
// One top-level item goes into the archive's folder as it is; several go into a folder named after the archive; a name
// that is taken gets " 2", " 3", … before its extension; resource forks and the Finder info are extended attributes;
// archives that can't be expanded (garbage, empty, stopped) give an error and leave nothing behind; a password the
// delegate doesn't give is an error. The archives are written by tests/archive-utility-fixtures/make-fixtures.py and
// tests/unar-fixtures/make-hqx.py. See tests/archive-utility.md.
// Usage: archive_utility_expander <fixtures> <hqx fixtures> <new directory>. Prints PASS/FAIL lines; exits 1 on a failure.
#import <Foundation/Foundation.h>
#import "AUExpander.h"
#include <stdio.h>
#include <sys/xattr.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static NSArray<NSString *> *listing(NSURL *folder)
{
    NSMutableArray *names = [NSMutableArray array];
    for (NSString *name in [[NSFileManager defaultManager] contentsOfDirectoryAtPath: [folder path] error: NULL] ?: @[])
        [names addObject: name];
    [names sortUsingSelector: @selector(compare:)];
    return names;
}

static NSString *text(NSURL *url)
{
    return [NSString stringWithContentsOfURL: url encoding: NSUTF8StringEncoding error: NULL];
}

@interface Recorder : NSObject <AUExpanderDelegate>
@property NSInteger progressCalls;
@property BOOL stop;
@property (copy) NSString *password;
@property NSInteger passwordAsked;
@end

@implementation Recorder
- (void)expander:(AUExpander *)expander didProgress:(double)fraction { _progressCalls++; }
- (BOOL)expanderShouldStop:(AUExpander *)expander { return _stop; }
- (NSString *)expanderNeedsPassword:(AUExpander *)expander { _passwordAsked++; return _password; }
@end

// Copies an archive into its own folder in work and expands it there
static NSURL *expandCopy(NSURL *fixtures, NSString *name, NSURL *work, NSString *folderName, id<AUExpanderDelegate> delegate, NSError **error)
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSURL *folder = [work URLByAppendingPathComponent: folderName isDirectory: YES];
    [fm createDirectoryAtURL: folder withIntermediateDirectories: YES attributes: nil error: NULL];
    NSURL *archive = [folder URLByAppendingPathComponent: name];
    [fm copyItemAtURL: [fixtures URLByAppendingPathComponent: name] toURL: archive error: NULL];
    AUExpander *expander = [[AUExpander alloc] initWithArchiveURL: archive];
    expander.delegate = delegate;
    return [expander expand: error];
}

static NSData *attribute(NSURL *url, const char *name)
{
    ssize_t size = getxattr([url fileSystemRepresentation], name, NULL, 0, 0, XATTR_NOFOLLOW);
    if (size < 0)
        return nil;
    NSMutableData *data = [NSMutableData dataWithLength: size];
    getxattr([url fileSystemRepresentation], name, [data mutableBytes], size, 0, XATTR_NOFOLLOW);
    return data;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 4) {
            fprintf(stderr, "usage: %s <fixtures> <hqx fixtures> <new directory>\n", argv[0]);
            return 2;
        }
        setvbuf(stdout, NULL, _IONBF, 0);
        NSFileManager *fm = [NSFileManager defaultManager];
        NSURL *fixtures = [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[1]] isDirectory: YES];
        NSURL *hqx = [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[2]] isDirectory: YES];
        NSURL *work = [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[3]] isDirectory: YES];
        [fm createDirectoryAtURL: work withIntermediateDirectories: YES attributes: nil error: NULL];
        NSError *error = nil;

        // Naming
        NSURL *names = [work URLByAppendingPathComponent: @"names" isDirectory: YES];
        [fm createDirectoryAtURL: names withIntermediateDirectories: YES attributes: nil error: NULL];
        expect([[AUExpander URLForName: @"free.txt" inFolder: names].lastPathComponent isEqual: @"free.txt"], @"a free name is used as it is");
        for (NSString *taken in @[ @"a.txt", @"a 2.txt", @"b", @"b 2", @"b 3" ])
            [fm createFileAtPath: [[names URLByAppendingPathComponent: taken] path] contents: nil attributes: nil];
        expect([[AUExpander URLForName: @"a.txt" inFolder: names].lastPathComponent isEqual: @"a 3.txt"], @"a taken name gets \" 3\" before the extension when \" 2\" is taken");
        expect([[AUExpander URLForName: @"b" inFolder: names].lastPathComponent isEqual: @"b 4"], @"a taken name without an extension gets the number at the end");
        [fm createFileAtPath: [[names URLByAppendingPathComponent: @"c.txt"] path] contents: nil attributes: nil];
        expect([[AUExpander URLForName: @"c.txt" inFolder: names].lastPathComponent isEqual: @"c 2.txt"], @"a taken name gets \" 2\" first");

        // One top-level file goes into the archive's folder
        Recorder *recorder = [[Recorder alloc] init];
        NSURL *created = expandCopy(fixtures, @"solo.zip", work, @"solo", recorder, &error);
        NSURL *soloFolder = [work URLByAppendingPathComponent: @"solo" isDirectory: YES];
        expect(created != nil && [created.lastPathComponent isEqual: @"hello.txt"] && [text(created) isEqual: @"Hello\n"],
               [NSString stringWithFormat: @"solo.zip: hello.txt next to the archive (%@, %@)", created.lastPathComponent, error]);
        expect([listing(soloFolder) isEqual: (@[ @"hello.txt", @"solo.zip" ])],
               [NSString stringWithFormat: @"solo.zip: nothing else is left (%@)", listing(soloFolder)]);

        // Expanding it again: the name is taken, so " 2"
        AUExpander *again = [[AUExpander alloc] initWithArchiveURL: [soloFolder URLByAppendingPathComponent: @"solo.zip"]];
        created = [again expand: &error];
        expect([created.lastPathComponent isEqual: @"hello 2.txt"], [NSString stringWithFormat: @"solo.zip again: hello 2.txt (%@)", created.lastPathComponent]);
        created = [again expand: &error];
        expect([created.lastPathComponent isEqual: @"hello 3.txt"], @"and then hello 3.txt");

        // Several top-level items: a folder named after the archive
        created = expandCopy(fixtures, @"multi.zip", work, @"multi", nil, &error);
        NSURL *multiFolder = [work URLByAppendingPathComponent: @"multi" isDirectory: YES];
        expect(created != nil && [created.lastPathComponent isEqual: @"multi"] && [listing(created) isEqual: (@[ @"one.txt", @"two.txt" ])],
               [NSString stringWithFormat: @"multi.zip: a folder multi with the files (%@ %@)", created.lastPathComponent, listing(created)]);
        // The folder name is taken (by the archive's own name without the extension, here a folder): " 2"
        again = [[AUExpander alloc] initWithArchiveURL: [multiFolder URLByAppendingPathComponent: @"multi.zip"]];
        created = [again expand: &error];
        expect([created.lastPathComponent isEqual: @"multi 2"] && [listing(created) isEqual: (@[ @"one.txt", @"two.txt" ])],
               [NSString stringWithFormat: @"multi.zip again: the folder multi 2 (%@)", created.lastPathComponent]);

        // One top-level folder goes there directly
        created = expandCopy(fixtures, @"folder.zip", work, @"folder", nil, &error);
        expect(created != nil && [created.lastPathComponent isEqual: @"Docs"] && [text([created URLByAppendingPathComponent: @"sub/deep.txt"]) isEqual: @"deep\n"]
                   && [text([created URLByAppendingPathComponent: @"readme.txt"]) isEqual: @"readme\n"],
               [NSString stringWithFormat: @"folder.zip: the folder Docs with its contents (%@)", created.lastPathComponent]);

        // A folder and a file: both in a folder named after the archive
        created = expandCopy(fixtures, @"mixed.zip", work, @"mixed", nil, &error);
        expect([created.lastPathComponent isEqual: @"mixed"] && [listing(created) isEqual: (@[ @"Docs", @"loose.txt" ])],
               [NSString stringWithFormat: @"mixed.zip: the folder mixed holds Docs and loose.txt (%@)", listing(created)]);

        // tar.gz, tar.bz2 and a gzip file expand in one go
        created = expandCopy(fixtures, @"tree.tar.gz", work, @"tgz", nil, &error);
        expect([created.lastPathComponent isEqual: @"Tree"] && [listing(created) isEqual: (@[ @"x.txt", @"y.txt" ])],
               [NSString stringWithFormat: @"tree.tar.gz: the folder Tree (%@ %@)", created.lastPathComponent, listing(created)]);
        created = expandCopy(fixtures, @"tree.tar.bz2", work, @"tbz", nil, &error);
        expect([created.lastPathComponent isEqual: @"Tree"] && [listing(created) isEqual: (@[ @"x.txt", @"y.txt" ])],
               [NSString stringWithFormat: @"tree.tar.bz2: the folder Tree (%@ %@)", created.lastPathComponent, listing(created)]);
        created = expandCopy(fixtures, @"notes.txt.gz", work, @"gz", nil, &error);
        expect([created.lastPathComponent isEqual: @"notes.txt"] && [text(created) isEqual: @"notes\n"],
               [NSString stringWithFormat: @"notes.txt.gz: notes.txt (%@)", created.lastPathComponent]);

        // The resource fork and the Finder info of a classic file stay as extended attributes
        created = expandCopy(hqx, @"both.hqx", work, @"hqx", nil, &error);
        NSData *finderInfo = created != nil ? attribute(created, "com.apple.FinderInfo") : nil;
        NSData *fork = created != nil ? attribute(created, "com.apple.ResourceFork") : nil;
        expect(created != nil && [created.lastPathComponent isEqual: @"Both Forks"], [NSString stringWithFormat: @"both.hqx: Both Forks (%@, %@)", created.lastPathComponent, error]);
        expect([finderInfo length] == 32 && memcmp([finderInfo bytes], "TEXTttxt", 8) == 0, @"both.hqx: the Finder info holds the file type and creator");
        expect([fork length] == 300, [NSString stringWithFormat: @"both.hqx: the resource fork is an attribute of 300 bytes (%lu)", (unsigned long) [fork length]]);
        expect(![[listing([created URLByDeletingLastPathComponent]) componentsJoinedByString: @"/"] containsString: @"._"], @"both.hqx: no AppleDouble file is left");

        // __MACOSX of a zip made on a Mac: the companion becomes the file's attributes, and the folder is not expanded
        created = expandCopy(fixtures, @"macosx.zip", work, @"macosx", nil, &error);
        expect([created.lastPathComponent isEqual: @"Mac.txt"] && [listing([created URLByDeletingLastPathComponent]) isEqual: (@[ @"Mac.txt", @"macosx.zip" ])],
               [NSString stringWithFormat: @"macosx.zip: no __MACOSX folder (%@)", listing([created URLByDeletingLastPathComponent])]);
        fork = created != nil ? attribute(created, "com.apple.ResourceFork") : nil;
        expect([fork length] == 300, [NSString stringWithFormat: @"macosx.zip: the resource fork of the companion (%lu bytes)", (unsigned long) [fork length]]);

        // Errors: nothing is left behind
        NSURL *garbageFolder = [work URLByAppendingPathComponent: @"garbage" isDirectory: YES];
        created = expandCopy(fixtures, @"garbage.zip", work, @"garbage", nil, &error);
        expect(created == nil && error != nil && [error.domain isEqual: AUExpanderErrorDomain] && [[error localizedDescription] length] > 0,
               [NSString stringWithFormat: @"garbage.zip: an error (%@)", error]);
        expect([listing(garbageFolder) isEqual: @[ @"garbage.zip" ]], [NSString stringWithFormat: @"garbage.zip: nothing is left (%@)", listing(garbageFolder)]);
        error = nil;
        created = expandCopy(fixtures, @"empty.zip", work, @"empty", nil, &error);
        expect(created == nil && error != nil, [NSString stringWithFormat: @"empty.zip: an error (%@)", error]);
        expect([listing([work URLByAppendingPathComponent: @"empty" isDirectory: YES]) isEqual: @[ @"empty.zip" ]], @"empty.zip: nothing is left");
        error = nil;
        created = [[[AUExpander alloc] initWithArchiveURL: [work URLByAppendingPathComponent: @"missing.zip"]] expand: &error];
        expect(created == nil && error != nil, @"a missing archive is an error");

        // Stopping: a cancelled error, nothing left
        Recorder *stopper = [[Recorder alloc] init];
        stopper.stop = YES;
        error = nil;
        created = expandCopy(fixtures, @"folder.zip", work, @"stopped", stopper, &error);
        NSArray *left = listing([work URLByAppendingPathComponent: @"stopped" isDirectory: YES]);
        expect(created == nil && [error.domain isEqual: NSCocoaErrorDomain] && error.code == NSUserCancelledError && [left isEqual: @[ @"folder.zip" ]],
               [NSString stringWithFormat: @"stopping: a cancelled error and nothing left (%@ %@)", error, left]);

        // The expander never leaves its work folder
        BOOL leftOver = NO;
        for (NSString *path in [fm subpathsAtPath: [work path]])
            leftOver |= [[path lastPathComponent] hasPrefix: @".ArchiveUtility."];
        expect(!leftOver, @"no work folder is left anywhere");

        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
