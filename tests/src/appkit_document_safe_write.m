// CFLAGS: -framework Cocoa
// An NSDocument is written beside its file and takes the file's place in one step, so that a writer that fails does not
// damage it; old writing methods never get the document's own path; a file that does not allow writing is refused with
// NSCocoaErrorDomain 513, as on macOS (hosted run 53086373980). What a save may overwrite follows hosted run
// 53089321108; where Darling differs from it on purpose, the case says so. appkit_document_safe_write_lib.c, next to this program,
// is inserted into it to make access() refuse. Keeping permissions and extended attributes needs a
// -replaceItemAtURL:... that keeps them. No window is made.
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/dyld.h>
#include <objc/runtime.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static int failures;
static int* refusal;
static int* fired;
static char* refusedPath;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

static NSString *folder;
static NSString *const type = @"public.plain-text";

// What the writer of a document does.
enum { Writes, HalfWithError, HalfSilently, HalfRaises, Nothing, Cancels };

static int writerCalls;
static NSString *givenPath;
static NSString *givenOriginal;
static NSSaveOperationType givenOperation;

static BOOL holds(NSString *path, NSString *text)
{
    return [[NSString stringWithContentsOfFile: path encoding: NSUTF8StringEncoding error: NULL] isEqualToString: text];
}

static void put(NSString *path, NSString *text)
{
    [text writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
}

static mode_t modeOf(NSString *path)
{
    struct stat info = {0};
    stat([path fileSystemRepresentation], &info);
    return info.st_mode & 07777;
}

// A folder of its own for each case, so that what a save leaves behind shows.
static NSString *fresh(NSString *name)
{
    NSString *path = [folder stringByAppendingPathComponent: name];
    [[NSFileManager defaultManager] createDirectoryAtPath: path withIntermediateDirectories: NO attributes: nil
        error: NULL];
    return path;
}

static NSUInteger count(NSString *path)
{
    return [[[NSFileManager defaultManager] contentsOfDirectoryAtPath: path error: NULL] count];
}

// The modern writer.
@interface SWDocument : NSDocument {
@public
    int behaviour;
    NSNumber *requestedMode;
    BOOL noAttributes;
    NSString *makesFolderAt; // the writer puts a folder there
    int told;
    BOOL decided;
    BOOL mayClose;
}
@end

@implementation SWDocument
+ (BOOL)autosavesInPlace { return YES; }
- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError **)error
{
    writerCalls++;
    givenPath = [[url path] copy];
    if (makesFolderAt != nil) {
        [[NSFileManager defaultManager] createDirectoryAtPath: makesFolderAt withIntermediateDirectories: NO
            attributes: nil error: NULL];
        put([makesFolderAt stringByAppendingPathComponent: @"theirs"], @"theirs");
    }
    if (behaviour == Nothing)
        return YES;
    if (behaviour == Cancels) {
        if (error != NULL)
            *error = [NSError errorWithDomain: NSCocoaErrorDomain code: NSUserCancelledError userInfo: nil];
        return NO;
    }
    put([url path], behaviour == Writes ? @"new" : @"half");
    if (behaviour == HalfRaises)
        [NSException raise: @"SWException" format: @"the test's writer raises"];
    if (behaviour == HalfWithError && error != NULL)
        *error = [NSError errorWithDomain: @"SWDomain" code: 7 userInfo: nil];
    return behaviour == Writes;
}
- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)typeName forSaveOperation:(NSSaveOperationType)operation
    originalContentsURL:(NSURL *)contentsURL error:(NSError **)error
{
    givenOriginal = [[contentsURL path] copy];
    return [super writeToURL: url ofType: typeName forSaveOperation: operation originalContentsURL: contentsURL
        error: error];
}
- (NSDictionary *)fileAttributesToWriteToURL:(NSURL *)url ofType:(NSString *)typeName
    forSaveOperation:(NSSaveOperationType)operation originalContentsURL:(NSURL *)contentsURL error:(NSError **)error
{
    if (noAttributes)
        return nil;
    if (requestedMode == nil)
        return [NSDictionary dictionary];
    return [NSDictionary dictionaryWithObject: requestedMode forKey: NSFilePosixPermissions];
}
- (BOOL)presentError:(NSError *)error
{
    told++;
    return NO;
}
- (void)document:(NSDocument *)document shouldClose:(BOOL)shouldClose contextInfo:(void *)info
{
    decided = YES;
    mayClose = shouldClose;
}
@end

// The oldest writer.
@interface SWPathDocument : NSDocument
@end

@implementation SWPathDocument
- (BOOL)writeToFile:(NSString *)path ofType:(NSString *)typeName
{
    writerCalls++;
    givenPath = [path copy];
    put(path, @"new");
    return YES;
}
@end

@interface SWOriginalDocument : NSDocument
@end

@implementation SWOriginalDocument
+ (BOOL)autosavesInPlace { return YES; }
- (NSData *)dataOfType:(NSString *)typeName error:(NSError **)error
{
    return [@"new" dataUsingEncoding: NSUTF8StringEncoding];
}
- (BOOL)writeToFile:(NSString *)path ofType:(NSString *)typeName originalFile:(NSString *)original
    saveOperation:(NSSaveOperationType)operation
{
    writerCalls++;
    givenPath = [path copy];
    givenOriginal = [original copy];
    givenOperation = operation;
    return [super writeToFile: path ofType: typeName originalFile: original saveOperation: operation];
}
@end

@interface SWBackupDocument : SWDocument
@end

@implementation SWBackupDocument
- (BOOL)writeWithBackupToFile:(NSString *)path ofType:(NSString *)typeName saveOperation:(NSSaveOperationType)operation
{
    givenOperation = operation;
    return [super writeWithBackupToFile: path ofType: typeName saveOperation: operation];
}
@end

// A package with one child for each name.
@interface SWPackageDocument : NSDocument {
@public
    NSArray *children;
    BOOL fails;
}
@end

@implementation SWPackageDocument
- (NSFileWrapper *)fileWrapperOfType:(NSString *)typeName error:(NSError **)error
{
    if (fails)
        return nil;
    NSFileWrapper *package = [[[NSFileWrapper alloc] initDirectoryWithFileWrappers: [NSDictionary dictionary]]
        autorelease];
    for (NSString *name in children)
        [package addRegularFileWithContents: [name dataUsingEncoding: NSUTF8StringEncoding] preferredFilename: name];
    return package;
}
@end

// A real alert makes a panel, which needs a window server.
static int questions;
static NSString *explained;

@interface SWAlert : NSObject
@end

@implementation SWAlert
- (void)setMessageText:(NSString *)text {}
- (void)setInformativeText:(NSString *)text { explained = [text copy]; }
- (id)addButtonWithTitle:(NSString *)title { return nil; }
- (NSModalResponse)runModal
{
    questions++;
    return NSAlertThirdButtonReturn;
}
@end

static id standInAlloc(id self, SEL _cmd)
{
    return [SWAlert alloc];
}

static BOOL save(NSDocument *document, NSString *path, NSSaveOperationType operation, NSError **error)
{
    return [document saveToURL: [NSURL fileURLWithPath: path] ofType: type forSaveOperation: operation error: error];
}

// A document saved at path, whose file then holds "old", with unsaved changes.
static id editedDocument(Class kind, NSString *path)
{
    id document = [[[kind alloc] init] autorelease];
    expect(save(document, path, NSSaveOperation, NULL), @"first save");
    put(path, @"old");
    [document setFileModificationDate: [[[NSFileManager defaultManager] attributesOfItemAtPath: path error: NULL]
        fileModificationDate]];
    [document updateChangeCount: NSChangeDone];
    writerCalls = 0;
    givenPath = givenOriginal = nil;
    return document;
}

// The old saving method. Where a writer it reaches is not implemented it raises, which must not end the test.
static void saveOldWay(NSDocument *document, NSString *path)
{
    @try {
        [document saveToFile: path saveOperation: NSSaveOperation delegate: nil didSaveSelector: NULL
            contextInfo: NULL];
    } @catch (NSException *exception) {
        expect(NO, @"saveToFile: no exception");
    }
}

static void failingWriters(void)
{
    struct { int behaviour; NSString *name; } cases[] = {
        { HalfWithError, @"half writer, error" }, { HalfSilently, @"half writer, no error" },
        { Nothing, @"writes nothing" }, { HalfRaises, @"raises" },
    };
    for (int i = 0; i < 4; i++) {
        printf("step: %s\n", [cases[i].name UTF8String]);
        NSString *here = fresh(cases[i].name);
        NSString *path = [here stringByAppendingPathComponent: @"doc.txt"];
        SWDocument *document = editedDocument([SWDocument class], path);
        document->behaviour = cases[i].behaviour;
        NSError *error = nil;
        BOOL saved = YES;
        BOOL raised = NO;
        @try {
            saved = save(document, path, NSSaveOperation, &error);
        } @catch (NSException *exception) {
            raised = YES;
        }
        if (cases[i].behaviour == HalfRaises)
            expect(raised, @"raises: the exception reaches the caller");
        else
            expect(!saved && error != nil, [cases[i].name stringByAppendingString: @": fails with an error"]);
        if (cases[i].behaviour == HalfWithError)
            expect([[error domain] isEqualToString: @"SWDomain"], @"half writer: the writer's error");
        expect(writerCalls == 1, [cases[i].name stringByAppendingString: @": the writer ran"]);
        expect(holds(path, @"old"), [cases[i].name stringByAppendingString: @": old bytes"]);
        expect([document isDocumentEdited], [cases[i].name stringByAppendingString: @": still edited"]);
        expect(count(here) == 1, [cases[i].name stringByAppendingString: @": nothing left over"]);
        expect(![givenPath isEqualToString: path], [cases[i].name stringByAppendingString: @": not the file itself"]);
    }

    printf("step: %s\n", "saveToFile: with a half writer");
    NSString *path = [fresh(@"old way") stringByAppendingPathComponent: @"doc.txt"];
    SWDocument *document = editedDocument([SWDocument class], path);
    document->behaviour = HalfWithError;
    if ([document respondsToSelector: @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:)]) {
        saveOldWay(document, path);
        expect(writerCalls == 1 && holds(path, @"old"), @"saveToFile: old bytes");
    }
}

static void metadataLinksAndPackages(void)
{
    printf("step: %s\n", "metadata");
    NSString *here = fresh(@"metadata");
    NSString *path = [here stringByAppendingPathComponent: @"doc.txt"];
    SWDocument *document = editedDocument([SWDocument class], path);
    chmod([path fileSystemRepresentation], 0600);
    setxattr([path fileSystemRepresentation], "org.darlinghq.test", "x", 1, 0, 0);
    expect(save(document, path, NSSaveOperation, NULL) && holds(path, @"new") && count(here) == 1, @"Save: written");
    expect(modeOf(path) == 0600, @"Save: permissions kept");
    expect(getxattr([path fileSystemRepresentation], "org.darlinghq.test", NULL, 0, 0, 0) == 1,
        @"Save: attribute kept");
    document->requestedMode = [NSNumber numberWithInt: 0640];
    expect(save(document, path, NSSaveOperation, NULL) && modeOf(path) == 0640, @"Save: requested permissions");

    printf("step: %s\n", "Save As over another file");
    NSString *other = [here stringByAppendingPathComponent: @"other.txt"];
    put(other, @"theirs");
    chmod([other fileSystemRepresentation], 0600);
    document->requestedMode = nil;
    expect(save(document, other, NSSaveAsOperation, NULL) && holds(other, @"new"), @"Save As: written");
    expect(modeOf(other) != 0600, @"Save As: nothing of the overwritten file is kept");
    expect([givenOriginal isEqualToString: path], @"Save As: the original is the old file");

    printf("step: %s\n", "never saved");
    givenOriginal = @"unset";
    SWDocument *untitled = [[[SWDocument alloc] init] autorelease];
    expect(save(untitled, [here stringByAppendingPathComponent: @"first.txt"], NSSaveOperation, NULL)
        && givenOriginal == nil, @"never saved: no original");

    printf("step: %s\n", "symbolic link");
    here = fresh(@"link");
    NSString *real = [here stringByAppendingPathComponent: @"real.txt"];
    NSString *link = [here stringByAppendingPathComponent: @"link.txt"];
    put(real, @"old");
    symlink("real.txt", [link fileSystemRepresentation]);
    SWDocument *linked = [[[SWDocument alloc] init] autorelease];
    struct stat info = {0};
    expect(save(linked, link, NSSaveOperation, NULL) && holds(real, @"new"), @"link: its target is written");
    expect(lstat([link fileSystemRepresentation], &info) == 0 && S_ISLNK(info.st_mode) && count(here) == 2,
        @"link: still a link");

    printf("step: %s\n", "package");
    here = fresh(@"package");
    NSString *package = [here stringByAppendingPathComponent: @"doc.pkg"];
    SWPackageDocument *packaged = [[[SWPackageDocument alloc] init] autorelease];
    packaged->children = [NSArray arrayWithObjects: @"a", @"b", nil];
    expect(save(packaged, package, NSSaveOperation, NULL) && count(package) == 2, @"package: written");
    packaged->children = [NSArray arrayWithObject: @"a"];
    expect(save(packaged, package, NSSaveOperation, NULL) && count(package) == 1, @"package: removed child is gone");
    packaged->fails = YES;
    expect(!save(packaged, package, NSSaveOperation, NULL) && count(package) == 1 && count(here) == 1,
        @"package: a failing write keeps it");
}

static void oldWriters(void)
{
    printf("step: %s\n", "writeToFile:ofType:");
    NSString *path = [fresh(@"path writer") stringByAppendingPathComponent: @"doc.txt"];
    id document = editedDocument([SWPathDocument class], path);
    expect(save(document, path, NSSaveOperation, NULL) && holds(path, @"new"), @"path writer: written");
    expect(writerCalls == 1 && ![givenPath isEqualToString: path], @"path writer: not the file itself");

    printf("step: %s\n", "writeToFile:ofType:originalFile:saveOperation:");
    path = [fresh(@"original writer") stringByAppendingPathComponent: @"doc.txt"];
    document = editedDocument([SWOriginalDocument class], path);
    expect(save(document, path, NSAutosaveInPlaceOperation, NULL) && holds(path, @"new"), @"original writer: written");
    expect(writerCalls == 1 && ![givenPath isEqualToString: path] && [givenOriginal isEqualToString: path],
        @"original writer: a new path and the original");
    expect(givenOperation == NSSaveToOperation, @"original writer: autosave given as Save To");

    printf("step: %s\n", "writeWithBackupToFile:");
    path = [fresh(@"backup writer") stringByAppendingPathComponent: @"doc.txt"];
    SWDocument *backup = editedDocument([SWBackupDocument class], path);
    chmod([path fileSystemRepresentation], 0600);
    expect(save(backup, path, NSAutosaveInPlaceOperation, NULL) && holds(path, @"new"), @"backup writer: written");
    expect(writerCalls == 1 && ![givenPath isEqualToString: path], @"backup writer: once, not the file itself");
    expect(givenOperation == NSSaveToOperation, @"backup writer: autosave given as Save To");
    expect(modeOf(path) == 0600, @"backup writer: permissions kept");
}

static void lockedFiles(void)
{
    struct { int error; NSInteger code; } cases[] = {
        { EACCES, NSFileWriteNoPermissionError }, { EPERM, NSFileWriteNoPermissionError },
        { EROFS, NSFileWriteVolumeReadOnlyError },
    };
    Class kinds[] = { [SWDocument class], [SWBackupDocument class] };
    NSSaveOperationType operations[] = { NSSaveOperation, NSAutosaveInPlaceOperation };
    printf("step: %s\n", "locked file");
    NSString *path = [fresh(@"locked") stringByAppendingPathComponent: @"doc.txt"];
    strlcpy(refusedPath, [path fileSystemRepresentation], 1024);
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 2; k++) {
            for (int o = 0; o < 2; o++) {
                SWDocument *document = editedDocument(kinds[k], path);
                *refusal = cases[i].error;
                *fired = 0;
                NSError *error = nil;
                BOOL saved = save(document, path, operations[o], &error);
                *refusal = 0;
                expect(*fired > 0, @"locked: the hook fired");
                expect(!saved && [[error domain] isEqualToString: NSCocoaErrorDomain]
                    && [error code] == cases[i].code, @"locked: refused with the code");
                expect(writerCalls == 0 && holds(path, @"old") && [document isDocumentEdited],
                    @"locked: nothing written");
            }
        }
    }

    printf("step: %s\n", "locked file, old way and Save As");
    SWDocument *document = editedDocument([SWDocument class], path);
    *refusal = EACCES;
    *fired = 0;
    if ([document respondsToSelector: @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:)]) {
        saveOldWay(document, path);
        expect(writerCalls == 0 && holds(path, @"old"), @"locked saveToFile: nothing written");
    }
    SWDocument *untitled = [[[SWDocument alloc] init] autorelease];
    // macOS replaces a file without write permission on Save As.
    expect(save(untitled, path, NSSaveAsOperation, NULL) && holds(path, @"new"), @"Save As onto a locked file: written");
    put(path, @"old");

    printf("step: %s\n", "Save As from a locked file");
    SWDocument *reader = editedDocument([SWDocument class], path);
    NSString *away = [fresh(@"away") stringByAppendingPathComponent: @"doc.txt"];
    *refusal = EACCES;
    BOOL savedAway = save(reader, away, NSSaveAsOperation, NULL);
    *refusal = 0;
    expect(savedAway && holds(away, @"new"), @"Save As from a locked file: written");

    printf("step: %s\n", "locked file, closed");
    document = editedDocument([SWDocument class], path);
    questions = 0;
    *refusal = EACCES;
    [document canCloseDocumentWithDelegate: document shouldCloseSelector: @selector(document:shouldClose:contextInfo:)
        contextInfo: NULL];
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
    while (!document->decided && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
    *refusal = 0;
    expect(questions == 1 && [explained rangeOfString: @"does not allow writing"].length > 0,
        @"locked close: asks with the reason");
    expect(document->decided && document->mayClose && holds(path, @"old"), @"locked close: Don't Save, file intact");
}

// A file with the Locked flag is never replaced, whatever the operation or the writer, and keeps the flag. access()
// does not know about the flag in Darling.
static void lockedByFlag(void)
{
    printf("step: %s\n", "file with the Locked flag");
    NSString *here = fresh(@"flagged");
    NSString *path = [here stringByAppendingPathComponent: @"doc.txt"];
    NSString *link = [fresh(@"flagged-link") stringByAppendingPathComponent: @"link.txt"];
    symlink([path fileSystemRepresentation], [link fileSystemRepresentation]);
    struct { Class kind; NSSaveOperationType operation; BOOL own; } cases[] = {
        { [SWDocument class], NSSaveOperation, YES },
        { [SWDocument class], NSAutosaveInPlaceOperation, YES },
        { [SWBackupDocument class], NSSaveOperation, YES },
        { [SWDocument class], NSSaveAsOperation, NO },
        { [SWDocument class], NSSaveToOperation, NO },
    };
    for (int i = 0; i < 5; i++) {
        for (int linked = 0; linked < 2; linked++) {
            SWDocument *document = cases[i].own ? editedDocument(cases[i].kind, path)
                : [[[cases[i].kind alloc] init] autorelease];
            put(path, @"old");
            [document setFileModificationDate: [[[NSFileManager defaultManager] attributesOfItemAtPath: path
                error: NULL] fileModificationDate]];
            if (chflags([path fileSystemRepresentation], UF_IMMUTABLE) != 0) {
                printf("SKIP: the file system keeps no file flags\n");
                return;
            }
            writerCalls = 0;
            NSError *error = nil;
            BOOL saved = save(document, linked ? link : path, cases[i].operation, &error);
            struct stat info = {0};
            stat([path fileSystemRepresentation], &info);
            expect(!saved && [[error domain] isEqualToString: NSCocoaErrorDomain]
                && [error code] == NSFileWriteNoPermissionError, @"flag: refused with 513");
            expect(writerCalls == 0 && holds(path, @"old") && count(here) == 1, @"flag: nothing written");
            expect((info.st_flags & UF_IMMUTABLE) != 0, @"flag: still set");
            chflags([path fileSystemRepresentation], 0);
        }
    }
}

// A wrapper of the old kind, which has only the method with a path.
static int oldWrapperWrites;

@interface SWOldWrapper : NSFileWrapper
@end

@implementation SWOldWrapper
- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)atomically updateFilenames:(BOOL)update
{
    oldWrapperWrites++;
    put(path, @"new");
    return YES;
}
@end

@interface SWWrapperDocument : NSDocument
@end

@implementation SWWrapperDocument
- (NSFileWrapper *)fileWrapperOfType:(NSString *)typeName error:(NSError **)error
{
    return [[[SWOldWrapper alloc] init] autorelease];
}
@end

// Stands in for a method of NSFileManager that fails.
static BOOL refuses(id self, SEL _cmd)
{
    return NO;
}

static void whatMayBeOverwritten(void)
{
    printf("step: %s\n", "onto a folder and a package");
    NSString *here = fresh(@"onto");
    NSString *folderTarget = [here stringByAppendingPathComponent: @"plain"];
    [[NSFileManager defaultManager] createDirectoryAtPath: folderTarget withIntermediateDirectories: NO
        attributes: nil error: NULL];
    put([folderTarget stringByAppendingPathComponent: @"theirs"], @"theirs");
    SWDocument *document = editedDocument([SWDocument class], [here stringByAppendingPathComponent: @"doc.txt"]);
    // macOS replaces the folder and its contents are gone; Darling refuses.
    NSError *error = nil;
    expect(!save(document, folderTarget, NSSaveAsOperation, &error)
        && [error code] == NSFileWriteFileExistsError, @"onto a folder: refused");
    expect(writerCalls == 0 && holds([folderTarget stringByAppendingPathComponent: @"theirs"], @"theirs")
        && [document isDocumentEdited], @"onto a folder: nothing touched");
    NSString *package = [here stringByAppendingPathComponent: @"other.rtfd"];
    [[NSFileManager defaultManager] createDirectoryAtPath: package withIntermediateDirectories: NO attributes: nil
        error: NULL];
    put([package stringByAppendingPathComponent: @"theirs"], @"theirs");
    expect(save(document, package, NSSaveAsOperation, NULL) && holds(package, @"new"), @"onto a package: replaced");

    // macOS fails this save; Darling writes the link's target and the link stays. The original is the link, as there.
    printf("step: %s\n", "a document at a link");
    here = fresh(@"at a link");
    NSString *real = [here stringByAppendingPathComponent: @"real.txt"];
    NSString *link = [here stringByAppendingPathComponent: @"link.txt"];
    put(real, @"old");
    symlink("real.txt", [link fileSystemRepresentation]);
    document = [[[SWDocument alloc] init] autorelease];
    [document setFileURL: [NSURL fileURLWithPath: link]];
    [document updateChangeCount: NSChangeDone];
    givenOriginal = nil;
    struct stat info = {0};
    expect(save(document, link, NSSaveOperation, NULL) && holds(real, @"new"), @"at a link: target written");
    expect([givenOriginal isEqualToString: link], @"at a link: the original is the link");
    expect(lstat([link fileSystemRepresentation], &info) == 0 && S_ISLNK(info.st_mode), @"at a link: still a link");
}

// A folder that appears where a file is to be written is left as it is.
static void foldersThatAppear(void)
{
    printf("step: %s\n", "folder made by the writer");
    NSString *here = fresh(@"appears");
    NSString *target = [here stringByAppendingPathComponent: @"late"];
    SWDocument *document = editedDocument([SWDocument class], [here stringByAppendingPathComponent: @"doc.txt"]);
    document->makesFolderAt = target;
    NSError *error = nil;
    BOOL saved = save(document, target, NSSaveAsOperation, &error);
    expect(writerCalls == 1 && !saved && [error code] == NSFileWriteFileExistsError,
        @"folder made by the writer: refused");
    expect(holds([target stringByAppendingPathComponent: @"theirs"], @"theirs") && count(here) == 2
        && [document isDocumentEdited], @"folder made by the writer: left as it is");

    printf("step: %s\n", "own file turned folder");
    here = fresh(@"turned");
    NSString *path = [here stringByAppendingPathComponent: @"doc.txt"];
    document = editedDocument([SWDocument class], path);
    [[NSFileManager defaultManager] removeItemAtPath: path error: NULL];
    [[NSFileManager defaultManager] createDirectoryAtPath: path withIntermediateDirectories: NO attributes: nil
        error: NULL];
    put([path stringByAppendingPathComponent: @"theirs"], @"theirs");
    // Not a change of another program that is asked about first.
    [document setFileModificationDate: [[[NSFileManager defaultManager] attributesOfItemAtPath: path error: NULL]
        fileModificationDate]];
    error = nil;
    saved = save(document, path, NSSaveOperation, &error);
    expect(!saved && [error code] == NSFileWriteFileExistsError, @"own file turned folder: refused");
    expect(holds([path stringByAppendingPathComponent: @"theirs"], @"theirs") && count(here) == 1
        && [document isDocumentEdited], @"own file turned folder: left as it is");
}

static void failuresOnTheWay(void)
{
    printf("step: %s\n", "no temporary folder");
    NSString *here = fresh(@"safewrite-nofolder");
    NSString *path = [here stringByAppendingPathComponent: @"doc.txt"];
    struct { int error; NSInteger code; } cases[] = {
        { EACCES, NSFileWriteNoPermissionError }, { ENOSPC, NSFileWriteOutOfSpaceError },
    };
    SWDocument *document = editedDocument([SWDocument class], path);
    for (int i = 0; i < 2; i++) {
        *refusal = cases[i].error;
        *fired = 0;
        NSError *error = nil;
        BOOL saved = save(document, path, NSSaveOperation, &error);
        *refusal = 0;
        expect(*fired == 1 && !saved && [error code] == cases[i].code, @"no temporary folder: the code");
        if (cases[i].error == EACCES)
            expect([[[error userInfo] objectForKey: NSFilePathErrorKey] isEqualToString: here],
                @"no temporary folder: names the folder");
        expect(writerCalls == 0 && holds(path, @"old") && [document isDocumentEdited],
            @"no temporary folder: old bytes, edited");
    }

    printf("step: %s\n", "a replacement that fails");
    here = fresh(@"no replace");
    path = [here stringByAppendingPathComponent: @"doc.txt"];
    document = editedDocument([SWDocument class], path);
    Method replace = class_getInstanceMethod([[NSFileManager defaultManager] class], @selector(replaceItemAtURL:
        withItemAtURL:backupItemName:options:resultingItemURL:error:));
    IMP before = method_setImplementation(replace, (IMP) refuses);
    NSError *error = nil;
    BOOL saved = save(document, path, NSSaveOperation, &error);
    method_setImplementation(replace, before);
    expect(!saved && error != nil && holds(path, @"old") && count(here) == 1 && [document isDocumentEdited],
        @"replace fails: old bytes, edited");

    printf("step: %s\n", "attributes that cannot be set");
    NSString *other = [here stringByAppendingPathComponent: @"other.txt"];
    put(other, @"theirs");
    document->requestedMode = [NSNumber numberWithInt: 0600];
    Method change = class_getInstanceMethod([[NSFileManager defaultManager] class],
        @selector(changeFileAttributes:atPath:));
    before = method_setImplementation(change, (IMP) refuses);
    error = nil;
    saved = save(document, other, NSSaveAsOperation, &error);
    method_setImplementation(change, before);
    expect(!saved && error != nil && holds(other, @"theirs") && count(here) == 2 && [document isDocumentEdited],
        @"attributes fail: nothing replaced, edited");

    // As on macOS, which gives no error object there.
    printf("step: %s\n", "no attributes and no error");
    document->requestedMode = nil;
    document->noAttributes = YES;
    error = nil;
    saved = save(document, path, NSSaveOperation, &error);
    expect(!saved && error != nil && holds(path, @"old"), @"nil attributes: fails with an error");
}

static void errorsOfOldWriters(void)
{
    printf("step: %s\n", "errors through the old methods");
    NSString *path = [fresh(@"old errors") stringByAppendingPathComponent: @"doc.txt"];
    SWDocument *backup = editedDocument([SWBackupDocument class], path);
    NSError *error = nil;
    backup->behaviour = HalfWithError;
    expect(!save(backup, path, NSSaveOperation, &error) && [[error domain] isEqualToString: @"SWDomain"],
        @"backup writer: the writer's error");
    backup->behaviour = Cancels;
    error = nil;
    expect(!save(backup, path, NSSaveOperation, &error) && [error code] == NSUserCancelledError,
        @"backup writer: a cancel stays one");

    SWDocument *document = editedDocument([SWDocument class], path);
    if ([document respondsToSelector: @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:)]) {
        int behaviours[] = { HalfWithError, Cancels };
        for (int i = 0; i < 2; i++) {
            document->behaviour = behaviours[i];
            document->told = 0;
            saveOldWay(document, path);
            expect(document->told == (i == 0 ? 1 : 0),
                i == 0 ? @"saveToFile: the error once" : @"saveToFile: a cancel shows nothing");
        }
    }

    printf("step: %s\n", "a wrapper of the old kind");
    SWWrapperDocument *wrapped = [[[SWWrapperDocument alloc] init] autorelease];
    oldWrapperWrites = 0;
    expect(save(wrapped, path, NSSaveAsOperation, NULL) && oldWrapperWrites == 1 && holds(path, @"new"),
        @"old wrapper: its method is called");
}

// Another program writes into the document's file while the writer, which writes beside it, runs and then fails.
@interface SWElsewhereDocument : SWDocument
@end

@implementation SWElsewhereDocument
- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError **)error
{
    if (behaviour != HalfWithError)
        return [super writeToURL: url ofType: typeName error: error];
    put([[self fileURL] path], @"theirs");
    [[NSFileManager defaultManager]
        setAttributes: [NSDictionary dictionaryWithObject: [NSDate dateWithTimeIntervalSince1970: 5000000]
                                                   forKey: NSFileModificationDate]
         ofItemAtPath: [[self fileURL] path] error: NULL];
    return NO;
}
@end

// A safe write that fails left the file alone, so the change in it stays another program's.
static void changesDuringFailedWrites(void)
{
    SEL old = @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:);
    for (int oldPath = 0; oldPath < 2; oldPath++) {
        NSString *what = [NSString stringWithFormat: @"changed during a failed write, old path %d", oldPath];
        printf("step: %s\n", [what UTF8String]);
        NSString *path = [fresh(what) stringByAppendingPathComponent: @"doc.txt"];
        SWDocument *document = editedDocument([SWElsewhereDocument class], path);
        if (oldPath && ![document respondsToSelector: old])
            continue;
        document->behaviour = HalfWithError;
        if (oldPath)
            saveOldWay(document, path);
        else
            expect(!save(document, path, NSAutosaveInPlaceOperation, NULL),
                [what stringByAppendingString: @": fails"]);
        document->behaviour = Writes;
        NSError *error = nil;
        expect(!save(document, path, NSAutosaveInPlaceOperation, &error) && [error code] == 67000,
            [what stringByAppendingString: @": still refused"]);
        expect(holds(path, @"theirs"), [what stringByAppendingString: @": file kept"]);
    }
}

int main(int argc, char** argv)
{
    refusal = dlsym(RTLD_DEFAULT, "darlingSafeWriteErrno");
    fired = dlsym(RTLD_DEFAULT, "darlingSafeWriteFired");
    refusedPath = dlsym(RTLD_DEFAULT, "darlingSafeWritePath");
    if (refusal == NULL || fired == NULL || refusedPath == NULL) {
        // start again with the library inserted
        char program[4096], library[4096];
        uint32_t size = sizeof(program);
        char* slash;
        if (getenv("SAFE_WRITE_FAULTS") != NULL || _NSGetExecutablePath(program, &size) != 0 ||
            (slash = strrchr(program, '/')) == NULL) {
            printf("FAIL: the interposing library is not loaded\n");
            return 1;
        }
        snprintf(library, sizeof(library), "%.*s/libappkit_document_safe_write_lib.dylib",
            (int)(slash - program), program);
        setenv("SAFE_WRITE_FAULTS", "1", 1);
        setenv("DYLD_INSERT_LIBRARIES", library, 1);
        execv(program, argv);
        perror("execv");
        return 1;
    }

    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!class_addMethod(object_getClass([NSAlert class]), @selector(alloc), (IMP) standInAlloc, "@@:")) {
        printf("FAIL: NSAlert has its own alloc, no stand-in\n");
        return 1;
    }
    char name[1024];
    // NSTemporaryDirectory() ends in a slash. The real path, so that a writer's paths compare.
    char real[1024];
    if (realpath([NSTemporaryDirectory() fileSystemRepresentation], real) == NULL)
        return 1;
    snprintf(name, sizeof(name), "%s/safe.XXXXXX", real);
    if (mkdtemp(name) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    folder = [NSString stringWithUTF8String: name];
    umask(022);

    failingWriters();
    metadataLinksAndPackages();
    oldWriters();
    lockedFiles();
    lockedByFlag();
    whatMayBeOverwritten();
    foldersThatAppear();
    failuresOnTheWay();
    errorsOfOldWriters();
    changesDuringFailedWrites();

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
