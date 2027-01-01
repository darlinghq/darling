// CFLAGS: -framework Foundation
// -[NSFileManager replaceItemAtURL:withItemAtURL:backupItemName:options:resultingItemURL:error:] removes what has
// the backup name before it puts a backup there. Without NSFileManagerItemReplacementWithoutDeletingBackupItem no
// backup remains, so the name must not be used at all: the call works as with nil, and a stale item of that name
// stays (macOS, measured for an empty name and the original's own). With the option, a name that is not a name in
// the original's folder, or that names the original or the new item, must be an error that touches nothing.
// ON PURPOSE DIFFERENT FROM macOS, do not "fix": with the option macOS deletes the folder (empty name), the original
// (its name in another case) or the new item (its name) and returns NO (measured on a hosted Mac).
// Every case has its own folders, so that even a removal gone wrong stays below `root`.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define EXPECT(cond, label, what) \
    do { if (!(cond)) { fprintf(stderr, "FAIL: %s: %s\n", label, what); failures++; } } while (0)

static NSFileManager* fm;
static NSString* root;

static NSString* join(NSString* directory, NSString* name) { return [directory stringByAppendingPathComponent:name]; }

static void write_file(NSString* path, NSString* text) {
    [text writeToFile:path atomically:NO encoding:NSUTF8StringEncoding error:NULL];
}

static int holds(NSString* path, NSString* text) {
    return [[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL] isEqualToString:text];
}

static void make_directory(NSString* path) {
    // mkdir fails on anything that already exists: what the test removes from is what it has just made.
    if (mkdir(path.fileSystemRepresentation, 0700) != 0) {
        perror("mkdir");
        exit(2);
    }
}

// root/<number>/parent/inner, with a neighbour in the two inner folders and a file in a folder below inner.
static NSString* make_folders(int number) {
    NSString* mine = join(root, [NSString stringWithFormat:@"%d", number]);
    NSString* parent = join(mine, @"parent");
    NSString* inner = join(parent, @"inner");
    make_directory(mine);
    make_directory(parent);
    make_directory(inner);
    write_file(join(parent, @"neighbour"), @"outer neighbour");
    write_file(join(inner, @"neighbour"), @"neighbour");
    make_directory(join(inner, @"sub"));
    write_file(join(inner, @"sub/file"), @"below");
    return inner;
}

static BOOL replace(NSString* inner, NSString* original, NSString* item, NSString* backup,
                    NSFileManagerItemReplacementOptions options, NSURL** result, NSError** error) {
    if (![root hasPrefix:@"/private/tmp/replace-backup."] || ![inner hasPrefix:[root stringByAppendingString:@"/"]]
        || ![join(inner, backup) hasPrefix:inner]) {
        fprintf(stderr, "FAIL: not in the test's own folder\n");
        exit(2);
    }
    return [fm replaceItemAtURL:[NSURL fileURLWithPath:join(inner, original)]
                  withItemAtURL:[NSURL fileURLWithPath:join(inner, item)]
                 backupItemName:backup options:options resultingItemURL:result error:error];
}

static NSUInteger entries(NSString* directory) {
    return [fm contentsOfDirectoryAtPath:directory error:NULL].count;
}

static void expect_neighbours(NSString* inner, const char* label) {
    EXPECT(holds(join(inner, @"sub/file"), @"below"), label, "file below untouched");
    EXPECT(holds(join(inner, @"neighbour"), @"neighbour"), label, "neighbour untouched");
    EXPECT(holds(join([inner stringByDeletingLastPathComponent], @"neighbour"), @"outer neighbour"), label,
           "outer neighbour untouched");
}

static void test_name(int number, const char* label, NSString* original, NSString* item, NSString* backup, BOOL kept) {
    NSString* inner = make_folders(number);
    // The new item is beside the original, or in a folder of its own with a file beside it.
    BOOL inFolder = [item rangeOfString:@"/"].location != NSNotFound;
    NSString* folder = join(inner, [item stringByDeletingLastPathComponent]);
    if (inFolder) {
        make_directory(folder);
        write_file(join(folder, @"other"), @"other");
    }
    write_file(join(inner, original), @"old");
    write_file(join(inner, item), @"new");
    NSURL* result = nil;
    NSError* error = nil;
    BOOL ok = replace(inner, original, item, backup, kept ? NSFileManagerItemReplacementWithoutDeletingBackupItem : 0,
                      &result, &error);
    if (kept) {
        // Refused, on purpose unlike macOS (see the top of the file).
        EXPECT(!ok && result == nil && error != nil, label, "refused with an error");
        EXPECT(holds(join(inner, original), @"old"), label, "original untouched");
        EXPECT(holds(join(inner, item), @"new"), label, "new item untouched");
        EXPECT(entries(inner) == 4, label, "nothing added or removed");
    } else {
        // The URL's path is not letter for letter the string it was made of: it decomposes composed letters.
        NSString* passed = [NSURL fileURLWithPath:join(inner, original)].path;
        EXPECT(ok && [result.path isEqualToString:passed], label, "replaced");
        EXPECT(holds(join(inner, original), @"new"), label, "new content");
        EXPECT(entries(inner) == (inFolder ? 4 : 3), label, "no backup and no new item left");
    }
    if (inFolder) {
        EXPECT(holds(join(folder, @"other"), @"other"), label, "the new item's folder untouched");
    }
    expect_neighbours(inner, label);
}

// kind 0: a stale backup, the option not set. 1: the same, option set. 2: option set, the stale backup is a hard link.
static void test_stale(int number, const char* label, int kind) {
    NSString* inner = make_folders(number);
    write_file(join(inner, @"doc"), @"old");
    write_file(join(inner, @"new.txt"), @"new");
    if (kind == 2) {
        // What an interrupted replacement could leave: the backup is the original's file under another name.
        link(join(inner, @"doc").fileSystemRepresentation, join(inner, @"doc.bak").fileSystemRepresentation);
    } else {
        write_file(join(inner, @"doc.bak"), @"stale");
    }
    NSURL* result = nil;
    NSError* error = nil;
    EXPECT(replace(inner, @"doc", @"new.txt", @"doc.bak", kind ? NSFileManagerItemReplacementWithoutDeletingBackupItem : 0,
                   &result, &error), label, "replaced");
    EXPECT(holds(join(inner, @"doc"), @"new"), label, "new content");
    EXPECT(holds(join(inner, @"doc.bak"), kind ? @"old" : @"stale"), label, "backup content");
    expect_neighbours(inner, label);
}

int main(void) {
    @autoreleasepool {
        fm = [NSFileManager defaultManager];
        char name[] = "/private/tmp/replace-backup.XXXXXX";
        if (mkdtemp(name) == NULL) {
            perror("mkdtemp");
            return 2;
        }
        root = [NSString stringWithUTF8String:name];

        // "café" precomposed and decomposed.
        NSString* composed = [NSString stringWithUTF8String:"caf\xc3\xa9"];
        NSString* decomposed = [NSString stringWithUTF8String:"cafe\xcc\x81"];
        // The file system path ends at a NUL.
        unichar zero = 0;
        NSString* nul = [NSString stringWithCharacters:&zero length:1];
        struct { const char* label; const char* kept; NSString* original; NSString* item; NSString* backup; } names[] = {
#define NAME(label, original, item, backup) { label, label ", kept", original, item, backup }
            NAME("empty name", @"doc", @"new.txt", @""),
            NAME("dot", @"doc", @"new.txt", @"."),
            NAME("dot dot", @"doc", @"new.txt", @".."),
            NAME("slash", @"doc", @"new.txt", @"/"),
            NAME("path", @"doc", @"new.txt", @"sub/file"),
            NAME("nul", @"doc", @"new.txt", nul),
            NAME("parent through nul", @"doc", @"new.txt", [@".." stringByAppendingString:nul]),
            NAME("original", @"doc", @"new.txt", @"doc"),
            NAME("original through nul", @"doc", @"new.txt", [@"doc" stringByAppendingString:nul]),
            NAME("original in another case", @"doc", @"new.txt", @"DOC"),
            NAME("original in another normalization", composed, @"new.txt", decomposed),
            NAME("new item", @"doc", @"new.txt", @"new.txt"),
            NAME("new item in another case", @"doc", @"new.txt", @"NEW.TXT"),
            NAME("folder holding the new item", @"doc", @"work/new.txt", @"work"),
        };
        int count = (int)(sizeof(names) / sizeof(names[0]));
        int number = 0;
        for (int i = 0; i < count; i++) {
            test_name(number++, names[i].label, names[i].original, names[i].item, names[i].backup, NO);
            test_name(number++, names[i].kept, names[i].original, names[i].item, names[i].backup, YES);
        }
        test_stale(number++, "stale backup without the option", 0);
        test_stale(number++, "stale backup", 1);
        test_stale(number++, "hard link as stale backup", 2);

        [fm removeItemAtPath:root error:NULL];
        printf(failures ? "FAIL\n" : "PASS\n");
        return failures ? 1 : 0;
    }
}
