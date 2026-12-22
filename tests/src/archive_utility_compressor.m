// CFLAGS: -framework Foundation -fobjc-arc -Isrc/ArchiveUtility -Isrc/external/unar/XADMaster src/ArchiveUtility/AUCompressor.m src/ArchiveUtility/AUExpander.m -F/System/Library/PrivateFrameworks -framework XADMaster
// ARGS: "$(mktemp -d)/c"
// Copyright (C) 2026 Lubos Dolezel
//
// Archive Utility's compressor (src/ArchiveUtility/AUCompressor), in process: "<name>.zip" for one item, "Archive.zip"
// for several, next to them; a name that is taken gets " 2"; a folder is kept as a folder, a file has no parent folder
// around it; Finder info and resource forks come back when the archive is expanded; symbolic links stay links; the
// items are not changed and nothing else is left, also when an item is missing or the compression was stopped. The
// archives are expanded with AUExpander. See tests/archive-utility.md.
// Usage: archive_utility_compressor <new directory>. Prints PASS/FAIL lines; exits 1 on a failure.
#import <Foundation/Foundation.h>
#import "AUCompressor.h"
#import "AUExpander.h"
#include <stdio.h>
#include <sys/stat.h>
#include <sys/xattr.h>

static int failures;
static NSFileManager *fm;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static NSArray<NSString *> *listing(NSURL *folder)
{
    return [[fm contentsOfDirectoryAtPath: [folder path] error: NULL] sortedArrayUsingSelector: @selector(compare:)];
}

static NSString *text(NSURL *url)
{
    return [NSString stringWithContentsOfURL: url encoding: NSUTF8StringEncoding error: NULL];
}

static NSURL *folder(NSURL *parent, NSString *name)
{
    NSURL *url = [parent URLByAppendingPathComponent: name isDirectory: YES];
    [fm createDirectoryAtURL: url withIntermediateDirectories: YES attributes: nil error: NULL];
    return url;
}

static NSURL *file(NSURL *parent, NSString *name, NSString *contents)
{
    NSURL *url = [parent URLByAppendingPathComponent: name];
    [contents writeToURL: url atomically: NO encoding: NSUTF8StringEncoding error: NULL];
    return url;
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

// The archive copied into a new folder and expanded there
static NSURL *expand(NSURL *archive, NSURL *work, NSString *name)
{
    NSURL *into = folder(work, name);
    NSURL *copy = [into URLByAppendingPathComponent: [archive lastPathComponent]];
    [fm copyItemAtURL: archive toURL: copy error: NULL];
    NSError *error = nil;
    NSURL *created = [[[AUExpander alloc] initWithArchiveURL: copy] expand: &error];
    if (created == nil)
        printf("expanding %s: %s\n", [name UTF8String], [[error description] UTF8String]);
    return created;
}

static NSURL *compress(NSArray<NSURL *> *items)
{
    NSError *error = nil;
    NSURL *created = [[[AUCompressor alloc] initWithItems: items] compress: &error];
    if (created == nil)
        printf("compressing: %s\n", [[error description] UTF8String]);
    return created;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        if (argc != 2) {
            fprintf(stderr, "usage: %s <new directory>\n", argv[0]);
            return 2;
        }
        fm = [NSFileManager defaultManager];
        NSURL *work = folder([NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[1]] isDirectory: YES], @"");
        NSURL *source = folder(work, @"source");
        NSURL *a = file(source, @"a.txt", @"first\n");
        NSURL *b = file(source, @"b", @"second\n");
        NSURL *docs = folder(source, @"Docs");
        file(folder(docs, @"sub"), @"deep.txt", @"deep\n");
        symlink("sub/deep.txt", [[docs URLByAppendingPathComponent: @"link"] fileSystemRepresentation]);
        uint8_t info[32] = { 'T', 'E', 'X', 'T', 't', 't', 'x', 't' };
        setxattr([a fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof info, 0, 0);
        setxattr([a fileSystemRepresentation], "com.apple.ResourceFork", "fork", 4, 0, 0);
        struct stat before;
        lstat([a fileSystemRepresentation], &before);

        // One file
        NSURL *archive = compress(@[ a ]);
        expect([archive.lastPathComponent isEqual: @"a.txt.zip"] && [listing(source) isEqual: (@[ @"Docs", @"a.txt", @"a.txt.zip", @"b" ])],
               [NSString stringWithFormat: @"a file gives a.txt.zip next to it, and nothing else (%@)", listing(source)]);
        NSURL *out = expand(archive, work, @"one");
        expect([out.lastPathComponent isEqual: @"a.txt"] && [text(out) isEqual: @"first\n"],
               [NSString stringWithFormat: @"the archive holds the file, without its folder (%@)", listing(folder(work, @"one"))]);
        NSData *finderInfo = attribute(out, "com.apple.FinderInfo"), *fork = attribute(out, "com.apple.ResourceFork");
        expect([finderInfo length] == 32 && memcmp([finderInfo bytes], "TEXTttxt", 8) == 0 && [fork isEqual: [@"fork" dataUsingEncoding: NSUTF8StringEncoding]],
               @"the Finder info and resource fork come back");

        // Taken name
        archive = compress(@[ a ]);
        expect([archive.lastPathComponent isEqual: @"a.txt 2.zip"],
               [NSString stringWithFormat: @"again: a.txt 2.zip (%@)", archive.lastPathComponent]);

        // One folder
        archive = compress(@[ docs ]);
        out = expand(archive, work, @"folder");
        expect([archive.lastPathComponent isEqual: @"Docs.zip"] && [out.lastPathComponent isEqual: @"Docs"]
                   && [text([out URLByAppendingPathComponent: @"sub/deep.txt"]) isEqual: @"deep\n"],
               [NSString stringWithFormat: @"a folder gives Docs.zip holding the folder (%@)", listing(folder(work, @"folder"))]);
        struct stat st;
        expect(lstat([[out URLByAppendingPathComponent: @"link"] fileSystemRepresentation], &st) == 0 && S_ISLNK(st.st_mode),
               @"a symbolic link in the folder stays a link");

        // Several items
        archive = compress(@[ a, b, docs ]);
        out = expand(archive, work, @"several");
        expect([archive.lastPathComponent isEqual: @"Archive.zip"], [NSString stringWithFormat: @"several items give Archive.zip (%@)", archive.lastPathComponent]);
        // The expander puts several top-level items in a folder named after the archive
        expect([out.lastPathComponent isEqual: @"Archive"] && [listing(out) isEqual: (@[ @"Docs", @"a.txt", @"b" ])]
                   && [text([out URLByAppendingPathComponent: @"Docs/sub/deep.txt"]) isEqual: @"deep\n"],
               [NSString stringWithFormat: @"the archive holds them at its top level (%@)", listing(out)]);
        finderInfo = attribute([out URLByAppendingPathComponent: @"a.txt"], "com.apple.FinderInfo");
        expect([finderInfo length] == 32 && memcmp([finderInfo bytes], "TEXTttxt", 8) == 0, @"several: the Finder info comes back");
        archive = compress(@[ a, b ]);
        expect([archive.lastPathComponent isEqual: @"Archive 2.zip"], [NSString stringWithFormat: @"again: Archive 2.zip (%@)", archive.lastPathComponent]);

        // The items are as they were
        lstat([a fileSystemRepresentation], &st);
        expect([text(a) isEqual: @"first\n"] && st.st_nlink == 1 && st.st_mode == before.st_mode
                   && st.st_mtimespec.tv_sec == before.st_mtimespec.tv_sec, @"the file is unchanged, with one link");

        // Failures leave nothing
        NSArray *left = listing(source);
        NSError *error = nil;
        AUCompressor *compressor = [[AUCompressor alloc] initWithItems: @[ [source URLByAppendingPathComponent: @"missing"], a ]];
        expect([compressor compress: &error] == nil && error != nil && [listing(source) isEqual: left],
               [NSString stringWithFormat: @"a missing item: an error, nothing left (%@ %@)", error.localizedDescription, listing(source)]);
        error = nil;
        compressor = [[AUCompressor alloc] initWithItems: @[ docs ]];
        [compressor stop];
        expect([compressor compress: &error] == nil && error.code == NSUserCancelledError && [listing(source) isEqual: left],
               [NSString stringWithFormat: @"stopped: cancelled, nothing left (%@ %@)", error, listing(source)]);

        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
