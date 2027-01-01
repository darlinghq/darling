// -[NSFileManager replaceItemAtURL:...] when a step fails that a test cannot make fail by itself: the hard link
// of a kept backup, the rename to the hidden backup name together with the swap that undoes the replacement, and
// lchown. nsfilemanager_replace_item_faults_lib.c, next to this program, is inserted into it to refuse them. A
// hook that never fired is a failure: the case then proved nothing. Exit 77 means that the group case did not run
// because the user has no usable second group.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// the bits of darlingTestFaultArmed, and the indexes of darlingTestFaultFired
enum { LINK, RENAME_TO_HIDDEN, SWAP_BACK, CHOWN };
static int* armed;
static int* fired;

static int failures;
#define EXPECT(cond, what) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", what); failures++; } } while (0)

static NSFileManager* fm;
static NSString* root;

static NSString* join(NSString* directory, NSString* name) { return [directory stringByAppendingPathComponent:name]; }

static void write_file(NSString* path, NSString* text, mode_t mode) {
    [text writeToFile:path atomically:NO encoding:NSUTF8StringEncoding error:NULL];
    chmod(path.fileSystemRepresentation, mode);
}

static BOOL holds(NSString* path, NSString* text) {
    return [[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL] isEqualToString:text];
}

static struct stat info(NSString* path) {
    struct stat st = {0};
    lstat(path.fileSystemRepresentation, &st);
    return st;
}

static NSString* folder(NSString* name) {
    NSString* path = join(root, name);
    mkdir(path.fileSystemRepresentation, 0700);
    return path;
}

static BOOL replace(NSString* original, NSString* item, NSString* backup, int faults, NSError** error) {
    memset(fired, 0, 4 * sizeof(int));
    *armed = faults;
    BOOL ok = [fm replaceItemAtURL:[NSURL fileURLWithPath:original] withItemAtURL:[NSURL fileURLWithPath:item]
                    backupItemName:backup
                           options:backup ? NSFileManagerItemReplacementWithoutDeletingBackupItem : 0
                  resultingItemURL:NULL error:error];
    *armed = 0;
    return ok;
}

static void report(int fault, const char* name) {
    printf("hook %s fired %d times\n", name, fired[fault]);
    EXPECT(fired[fault] > 0, "the hook fired");
}

static void test_link_refused(void) {
    NSString* here = folder(@"link");
    NSString* original = join(here, @"doc");
    NSString* item = join(here, @"doc.new");
    NSString* backup = join(here, @"doc.bak");
    write_file(original, @"old", 0600);
    write_file(item, @"new", 0644);
    ino_t file = info(original).st_ino;
    NSError* error = nil;
    EXPECT(replace(original, item, @"doc.bak", 1 << LINK, &error), "replace without a hard link");
    report(LINK, "linkat");
    EXPECT(holds(original, @"new") && holds(backup, @"old"), "content without a hard link");
    EXPECT(info(backup).st_ino == file && (info(backup).st_mode & 07777) == 0600, "the backup is the old file");
    EXPECT([fm contentsOfDirectoryAtPath:here error:NULL].count == 2, "nothing left behind without a hard link");
}

// A package, so that the names are swapped. The rename that gives the old one its backup name fails.
static void test_backup_rename_refused(BOOL undoFails) {
    NSString* here = folder(undoFails ? @"stuck" : @"undone");
    NSString* original = folder([undoFails ? @"stuck" : @"undone" stringByAppendingPathComponent:@"doc.pkg"]);
    NSString* item = folder([undoFails ? @"stuck" : @"undone" stringByAppendingPathComponent:@"doc.new"]);
    write_file(join(original, @"child"), @"old", 0644);
    write_file(join(item, @"child"), @"new", 0644);
    NSError* error = nil;
    EXPECT(!replace(original, item, @"doc.bak", 1 << RENAME_TO_HIDDEN | (undoFails ? 1 << SWAP_BACK : 0), &error),
           "a backup that cannot be made is an error");
    report(RENAME_TO_HIDDEN, "rename");
    NSURL* location = error.userInfo[@"NSFileOriginalItemLocationKey"];
    if (undoFails) {
        report(SWAP_BACK, "renamex_np");
        EXPECT([location.path isEqualToString:item], "the error says where the original is");
        EXPECT(holds(join(original, @"child"), @"new") && holds(join(item, @"child"), @"old"), "the old content is there");
    } else {
        EXPECT(error != nil && location == nil, "an error without a location after an undone replacement");
        EXPECT(holds(join(original, @"child"), @"old") && holds(join(item, @"child"), @"new"), "both are back");
    }
    EXPECT([fm contentsOfDirectoryAtPath:here error:NULL].count == 2, "no other name is left");
}

// Returns NO if the user has no group to give the original that a new file would not have anyway.
static BOOL test_group_not_kept(void) {
    NSString* here = folder(@"group");
    NSString* original = join(here, @"doc");
    NSString* item = join(here, @"doc.new");
    write_file(item, @"new", 0644);
    gid_t newGroup = info(item).st_gid, other = newGroup;
    gid_t groups[64];
    int count = getgroups(64, groups);
    for (int i = 0; i < count && other == newGroup; i++) {
        write_file(original, @"old", 0600);
        if (groups[i] != newGroup && chown(original.fileSystemRepresentation, (uid_t)-1, groups[i]) == 0 &&
            chmod(original.fileSystemRepresentation, 02660) == 0 && info(original).st_gid == groups[i] &&
            (info(original).st_mode & 07777) == 02660) {
            other = groups[i];
        }
    }
    if (other == newGroup) return NO;

    // Without the fault the group and the set-group-ID bit are kept, so the case below loses them to the fault.
    EXPECT(replace(original, item, nil, 0, NULL), "replace keeping the group");
    EXPECT(info(original).st_gid == other && (info(original).st_mode & 07777) == 02660, "group and mode kept");
    write_file(item, @"newer", 0644);
    EXPECT(replace(original, item, nil, 1 << CHOWN, NULL), "replace with a refused lchown");
    report(CHOWN, "lchown");
    EXPECT(holds(original, @"newer"), "content with a refused lchown");
    EXPECT(info(original).st_gid == newGroup && (info(original).st_mode & 07777) == 0600,
           "another group gets no more than everyone");
    return YES;
}

int main(int argc, char** argv) {
    armed = dlsym(RTLD_DEFAULT, "darlingTestFaultArmed");
    fired = dlsym(RTLD_DEFAULT, "darlingTestFaultFired");
    if (armed == NULL || fired == NULL) {
        // start again with the library inserted
        char program[4096], library[4096];
        uint32_t size = sizeof(program);
        char* slash;
        if (getenv("REPLACE_ITEM_FAULTS") != NULL || _NSGetExecutablePath(program, &size) != 0 ||
            (slash = strrchr(program, '/')) == NULL) {
            fprintf(stderr, "FAIL: the interposing library is not loaded\n");
            return 1;
        }
        snprintf(library, sizeof(library), "%.*s/libnsfilemanager_replace_item_faults_lib.dylib",
                 (int)(slash - program), program);
        setenv("REPLACE_ITEM_FAULTS", "1", 1);
        setenv("DYLD_INSERT_LIBRARIES", library, 1);
        execv(program, argv);
        perror("execv");
        return 1;
    }
    @autoreleasepool {
        fm = [NSFileManager defaultManager];
        char name[] = "/private/tmp/replace-item-faults.XXXXXX";
        if (mkdtemp(name) == NULL) {
            perror("mkdtemp");
            return 1;
        }
        root = [NSString stringWithUTF8String:name];
        umask(022);

        test_link_refused();
        test_backup_rename_refused(NO);
        test_backup_rename_refused(YES);
        BOOL grouped = test_group_not_kept();

        [fm removeItemAtPath:root error:NULL];
        if (!grouped) printf("group fallback: not run, no usable second group\n");
        printf(failures ? "FAIL\n" : grouped ? "PASS\n" : "NOT RUN IN FULL\n");
        return failures ? 1 : grouped ? 0 : 77;
    }
}
