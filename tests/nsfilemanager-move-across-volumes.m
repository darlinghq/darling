// Copyright (C) 2026 Lubos Dolezel
//
// NSFileManager moves an item to a directory on another volume (its documentation says a move works across
// volumes): the item arrives with its content, the source is gone, and a failed move leaves the source in place.
// The destination is a directory on a different device than /private/tmp; without one the test is skipped.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, what) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", what); failures++; } } while (0)

static dev_t device_of(NSString* path) {
    struct stat st;
    return stat(path.fileSystemRepresentation, &st) == 0 ? st.st_dev : (dev_t)-1;
}

int main(void) {
    @autoreleasepool {
        NSFileManager* fm = [NSFileManager defaultManager];
        NSString* source_root = [NSString stringWithFormat:@"/private/tmp/move-volumes-%d", getpid()];
        NSString* other = nil;
        for (NSString* candidate in @[ @"/Volumes/SystemRoot/tmp", @"/Volumes/SystemRoot/var/tmp", @"/dev/shm" ]) {
            BOOL directory = NO;
            if ([fm fileExistsAtPath:candidate isDirectory:&directory] && directory && access(candidate.fileSystemRepresentation, W_OK) == 0 &&
                device_of(candidate) != device_of(@"/private/tmp")) {
                other = candidate;
                break;
            }
        }
        if (!other) {
            printf("SKIP: no writable directory on another device than /private/tmp\n");
            return 0;
        }
        NSString* destination = [other stringByAppendingPathComponent:[NSString stringWithFormat:@"move-volumes-%d", getpid()]];

        CHECK([fm createDirectoryAtPath:[source_root stringByAppendingPathComponent:@"sub"] withIntermediateDirectories:YES attributes:nil error:NULL], "create the source tree");
        CHECK([@"content" writeToFile:[source_root stringByAppendingPathComponent:@"sub/file"] atomically:NO encoding:NSUTF8StringEncoding error:NULL], "create the source file");

        NSError* error = nil;
        BOOL moved = [fm moveItemAtURL:[NSURL fileURLWithPath:source_root] toURL:[NSURL fileURLWithPath:destination] error:&error];
        CHECK(moved, "moveItemAtURL across devices succeeds");
        if (!moved)
            fprintf(stderr, "  error: %s\n", error.description.UTF8String);
        CHECK(![fm fileExistsAtPath:source_root], "the source is gone");
        NSString* text = [NSString stringWithContentsOfFile:[destination stringByAppendingPathComponent:@"sub/file"] encoding:NSUTF8StringEncoding error:NULL];
        CHECK([text isEqualToString:@"content"], "the content arrived");

        // a file moved back with the path variant
        NSString* file_back = [source_root stringByAppendingString:@"-file"];
        error = nil;
        CHECK([fm moveItemAtPath:[destination stringByAppendingPathComponent:@"sub/file"] toPath:file_back error:&error], "moveItemAtPath across devices succeeds");
        CHECK([fm fileExistsAtPath:file_back] && ![fm fileExistsAtPath:[destination stringByAppendingPathComponent:@"sub/file"]], "the file moved back");

        // a failing cross-device move keeps the source
        NSString* missing_parent = [other stringByAppendingPathComponent:@"no-such-directory/target"];
        error = nil;
        CHECK(![fm moveItemAtPath:file_back toPath:missing_parent error:&error] && error != nil, "a move to a missing parent fails with an error");
        CHECK([fm fileExistsAtPath:file_back], "a failed move keeps the source");

        [fm removeItemAtPath:file_back error:NULL];
        [fm removeItemAtPath:destination error:NULL];
    }
    if (failures)
        return 1;
    printf("PASS: nsfilemanager-move-across-volumes\n");
    return 0;
}
