// CFLAGS: -framework Cocoa
// An NSDocument is written beside its file and takes the file's place in one step, so that a writer that fails does not
// damage it. Keeping permissions and extended attributes needs a
// -replaceItemAtURL:... that keeps them. No window is made.
#import <Cocoa/Cocoa.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static int failures;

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
enum { Writes, HalfWithError, HalfSilently, HalfRaises, Nothing };

static int writerCalls;
static NSString *givenPath;
static NSString *givenOriginal;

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
}
@end

@implementation SWDocument
+ (BOOL)autosavesInPlace { return YES; }
- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError **)error
{
    writerCalls++;
    givenPath = [[url path] copy];
    if (behaviour == Nothing)
        return YES;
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
    if (requestedMode == nil)
        return [NSDictionary dictionary];
    return [NSDictionary dictionaryWithObject: requestedMode forKey: NSFilePosixPermissions];
}
- (BOOL)presentError:(NSError *)error { return NO; }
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
        expect(count(here) == 1, [cases[i].name stringByAppendingString: @": nothing left over"]);
        expect(![givenPath isEqualToString: path], [cases[i].name stringByAppendingString: @": not the file itself"]);
    }

    printf("step: %s\n", "saveToFile: with a half writer");
    NSString *path = [fresh(@"old way") stringByAppendingPathComponent: @"doc.txt"];
    SWDocument *document = editedDocument([SWDocument class], path);
    document->behaviour = HalfWithError;
    if ([document respondsToSelector: @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:)]) {
        [document saveToFile: path saveOperation: NSSaveOperation delegate: nil didSaveSelector: NULL
            contextInfo: NULL];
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

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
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

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
