// CFLAGS: -framework Cocoa
// An NSDocument whose save fails while it closes must say so and offer a way out, also when the application quits:
// -terminate: closes the documents through -closeAllDocumentsWithDelegate:didCloseAllSelector:contextInfo:, which is
// what this calls. The question (Save As, Cancel, Don't Save) and the one report of a failing autosave are our design.
// No window is made: stand-ins answer for NSAlert and for the save panel.
#import <Cocoa/Cocoa.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;
static int questions;
static NSModalResponse answer;
static NSString *asked;
static NSString *explained;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

static void waitFor(const BOOL *done)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
    while (!*(volatile const BOOL *) done && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
}

// A real alert makes a panel, which needs a window server.
@interface FSAlert : NSObject
@end

@implementation FSAlert
- (void)setMessageText:(NSString *)text { [asked release]; asked = [text copy]; }
- (void)setInformativeText:(NSString *)text { [explained release]; explained = [text copy]; }
- (id)addButtonWithTitle:(NSString *)title { return nil; }
- (NSModalResponse)runModal
{
    questions++;
    return answer;
}
@end

static id standInAlloc(id self, SEL _cmd)
{
    return [FSAlert alloc];
}

static NSString *const type = @"public.plain-text";
static NSString *const reason = @"the test's writer fails";

@interface FSDocument : NSDocument {
@public
    BOOL fails;
    NSInteger failureCode;
    BOOL decided;
    BOOL mayClose;
    int told;
    NSString *toldReason;
    int panels;
    NSSaveOperationType panelOperation;
}
@end

@implementation FSDocument
+ (BOOL)autosavesInPlace { return YES; }
- (NSData *)dataOfType:(NSString *)typeName error:(NSError **)error
{
    if (!fails)
        return [@"new" dataUsingEncoding: NSUTF8StringEncoding];
    if (error != NULL)
        *error = [NSError errorWithDomain: NSCocoaErrorDomain code: failureCode userInfo:
            [NSDictionary dictionaryWithObject: reason forKey: NSLocalizedDescriptionKey]];
    return nil;
}
- (BOOL)presentError:(NSError *)error
{
    told++;
    toldReason = [[error localizedDescription] copy];
    return NO;
}
// The panel is answered with a file beside the first one, which can be written.
- (void)runModalSavePanelForSaveOperation:(NSSaveOperationType)operation delegate:(id)delegate
    didSaveSelector:(SEL)selector contextInfo:(void *)info
{
    panels++;
    panelOperation = operation;
    fails = NO;
    [self saveToURL: [NSURL fileURLWithPath: [[[self fileURL] path] stringByAppendingString: @".as.txt"]] ofType: type
        forSaveOperation: operation delegate: delegate didSaveSelector: selector contextInfo: info];
}
- (void)document:(NSDocument *)document shouldClose:(BOOL)shouldClose contextInfo:(void *)info
{
    decided = YES;
    mayClose = shouldClose;
}
@end

@interface FSManualDocument : FSDocument
@end

@implementation FSManualDocument
+ (BOOL)autosavesInPlace { return NO; }
@end

// A writer that takes over the whole safe write and fails without saying why.
@interface FSSilentDocument : FSManualDocument
@end

@implementation FSSilentDocument
- (BOOL)writeSafelyToURL:(NSURL *)url ofType:(NSString *)typeName forSaveOperation:(NSSaveOperationType)operation
    error:(NSError **)error
{
    return !fails && [super writeSafelyToURL: url ofType: typeName forSaveOperation: operation error: error];
}
@end

@interface FSQuit : NSObject {
@public
    BOOL done;
    BOOL closedAll;
}
@end

@implementation FSQuit
- (void)documentController:(NSDocumentController *)controller didCloseAll:(BOOL)didCloseAll contextInfo:(void *)info
{
    done = YES;
    closedAll = didCloseAll;
}
@end

static NSString *folder;

static BOOL holds(NSString *path, NSString *text)
{
    return [[NSString stringWithContentsOfFile: path encoding: NSUTF8StringEncoding error: NULL] isEqualToString: text];
}

// A saved, then edited document whose next save writes "new" over "old", or fails.
static FSDocument *editedDocument(Class kind, NSString *path, BOOL fails)
{
    FSDocument *document = [[[kind alloc] init] autorelease];
    document->failureCode = NSFileWriteUnknownError;
    expect([document saveToURL: [NSURL fileURLWithPath: path] ofType: type forSaveOperation: NSSaveOperation
        error: NULL], @"first save");
    [@"old" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
    [document setFileModificationDate: [[[NSFileManager defaultManager] attributesOfItemAtPath: path error: NULL]
        fileModificationDate]];
    [document updateChangeCount: NSChangeDone];
    document->fails = fails;
    return document;
}

static void close_(FSDocument *document, NSModalResponse response)
{
    answer = response;
    questions = 0;
    document->decided = NO;
    [document canCloseDocumentWithDelegate: document
                       shouldCloseSelector: @selector(document:shouldClose:contextInfo:)
                               contextInfo: NULL];
    waitFor(&document->decided);
    printf("close: %d questions, decided %d, may close %d\n", questions, document->decided, document->mayClose);
}

// Quits as far as -terminate: does before it ends the process.
static void closeAll(FSDocument *first, FSDocument *second, NSModalResponse response, FSQuit *quit)
{
    NSDocumentController *controller = [NSDocumentController sharedDocumentController];
    if (![[controller documents] containsObject: first])
        [controller addDocument: first];
    if (![[controller documents] containsObject: second])
        [controller addDocument: second];
    answer = response;
    questions = 0;
    quit->done = NO;
    [controller closeAllDocumentsWithDelegate: quit
                          didCloseAllSelector: @selector(documentController:didCloseAll:contextInfo:)
                                  contextInfo: NULL];
    waitFor(&quit->done);
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!class_addMethod(object_getClass([NSAlert class]), @selector(alloc), (IMP) standInAlloc, "@@:")) {
        printf("FAIL: NSAlert has its own alloc, no stand-in\n");
        return 1;
    }

    char name[1024];
    // NSTemporaryDirectory() ends in a slash.
    snprintf(name, sizeof(name), "%s",
        [[NSTemporaryDirectory() stringByAppendingPathComponent: @"failed.XXXXXX"] fileSystemRepresentation]);
    if (mkdtemp(name) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    folder = [NSString stringWithUTF8String: name];
    NSString *path = [folder stringByAppendingPathComponent: @"write.txt"];

    printf("step: %s\n", "a failed write, closed");
    FSDocument *document = editedDocument([FSDocument class], path, YES);
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 1 && document->decided && !document->mayClose, @"failed save: Cancel keeps it open");
    expect([asked rangeOfString: @"could not be saved"].length > 0, @"failed save: the question says so");
    expect([explained isEqualToString: reason], @"failed save: the error's text is shown");
    expect([document isDocumentEdited] && holds(path, @"old"), @"failed save: Cancel keeps both");
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 1 && document->decided && document->mayClose, @"failed save: Don't Save closes");
    expect(holds(path, @"old"), @"failed save: Don't Save leaves the file");
    close_(document, NSAlertFirstButtonReturn);
    expect(document->panels == 1 && document->panelOperation == NSSaveAsOperation, @"failed save: Save As asks where");
    expect(document->decided && document->mayClose, @"failed save: Save As closes");
    expect(holds([path stringByAppendingString: @".as.txt"], @"new") && holds(path, @"old"), @"Save As: written");

    printf("step: %s\n", "a cancelled save, closed");
    document = editedDocument([FSDocument class], path, YES);
    document->failureCode = NSUserCancelledError;
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 0 && document->decided && !document->mayClose, @"cancelled save: no question, stays open");

    printf("step: %s\n", "no autosaving in place");
    document = editedDocument([FSManualDocument class], path, YES);
    close_(document, NSAlertFirstButtonReturn);
    expect(questions == 1 && [asked rangeOfString: @"save the changes"].length > 0, @"manual: today's question");
    expect(document->told == 1 && document->decided && !document->mayClose, @"manual: failed Save is reported");

    printf("step: %s\n", "a save without an error");
    document = editedDocument([FSSilentDocument class], path, YES);
    close_(document, NSAlertFirstButtonReturn);
    expect(document->told == 1 && [document->toldReason length] > 0, @"a save without an error: presents one");
    expect(document->decided && !document->mayClose && holds(path, @"old"), @"a save without an error: stays open");

    // A real failure that depends on no permission: the folder is gone.
    printf("step: %s\n", "the folder is gone");
    NSString *gone = [folder stringByAppendingPathComponent: @"gone"];
    [[NSFileManager defaultManager] createDirectoryAtPath: gone withIntermediateDirectories: NO attributes: nil
        error: NULL];
    path = [gone stringByAppendingPathComponent: @"gone.txt"];
    document = editedDocument([FSDocument class], path, NO);
    expect([[NSFileManager defaultManager] removeItemAtPath: gone error: NULL], @"folder gone: removed");
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 1 && document->decided && document->mayClose, @"folder gone: asked, Don't Save closes");
    expect([explained length] > 0 && ![[NSFileManager defaultManager] fileExistsAtPath: gone],
        @"folder gone: says why, nothing written");

    // The method is private to Darling.
    SEL timer = NSSelectorFromString(@"_autosaveAfterDelay");
    path = [folder stringByAppendingPathComponent: @"timer.txt"];
    document = editedDocument([FSDocument class], path, YES);
    if ([document respondsToSelector: timer]) {
        printf("step: %s\n", "timer");
        [document performSelector: timer];
        [document performSelector: timer];
        expect(document->told == 1, @"timer: a failing autosave is reported once");
        document->fails = NO;
        [document performSelector: timer];
        expect(document->told == 1 && ![document isDocumentEdited], @"timer: a good autosave says nothing");
        document->fails = YES;
        [document updateChangeCount: NSChangeDone];
        [document performSelector: timer];
        expect(document->told == 2, @"timer: reported again after a save");
    }

    FSQuit *quit = [[[FSQuit alloc] init] autorelease];
    NSString *good = [folder stringByAppendingPathComponent: @"good.txt"];
    path = [folder stringByAppendingPathComponent: @"bad.txt"];

    printf("step: %s\n", "quit, Cancel");
    FSDocument *fine = editedDocument([FSDocument class], good, NO);
    document = editedDocument([FSDocument class], path, YES);
    closeAll(fine, document, NSAlertSecondButtonReturn, quit);
    expect(questions == 1 && quit->done && !quit->closedAll, @"quit: Cancel stops it");
    expect([[[NSDocumentController sharedDocumentController] documents] count] == 2, @"quit: both still open");

    printf("step: %s\n", "quit, Don't Save");
    closeAll(fine, document, NSAlertThirdButtonReturn, quit);
    expect(questions == 1 && quit->done && quit->closedAll, @"quit: Don't Save lets it go on");
    expect(holds(good, @"new") && holds(path, @"old"), @"quit: the other one saved, the failing one's file kept");

    // The failing document second in turn.
    printf("step: %s\n", "quit, the failing one last");
    fine = editedDocument([FSDocument class], good, NO);
    document = editedDocument([FSDocument class], path, YES);
    closeAll(document, fine, NSAlertSecondButtonReturn, quit);
    expect(questions == 1 && quit->done && !quit->closedAll && holds(good, @"new"), @"quit: the good one closed first");
    expect([[[NSDocumentController sharedDocumentController] documents] containsObject: document],
        @"quit: the failing one still open");

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
