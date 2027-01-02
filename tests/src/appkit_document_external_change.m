// CFLAGS: -framework Cocoa
// An NSDocument must not overwrite a file another program changed: neither an autosave in place, closing nor a direct
// save of a document that autosaves in place does. Apple documents the check only for the alert of -saveDocumentWithDelegate:didSaveSelector:contextInfo:;
// macOS fails both an autosave and saveToURL:...NSSaveOperation with NSCocoaErrorDomain 67000 (hosted runs
// 53085100681 and 53085780783). Asking on close and the timer's report are our design, checked only without
// -DON_MACOS (the define of the comparison run on macOS).
// No window is made: the question asked on closing is answered by a stand-in for NSAlert.
#import <Cocoa/Cocoa.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;
static int questions;
static NSModalResponse answer;
static int panels;
static NSInteger panelAnswer;

// A save or a question may answer after the call returns.
static void waitFor(const BOOL *done)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
    while (!*(volatile const BOOL *) done && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
}

// A document that autosaves in place starts to save after the method has returned.
static void settle(void)
{
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]];
}

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

// A real alert makes a panel, which needs a window server. What the real one shows is therefore not tested.
@interface ECAlert : NSObject
@end

@implementation ECAlert
- (void)setMessageText:(NSString *)text {}
- (void)setInformativeText:(NSString *)text {}
- (id)addButtonWithTitle:(NSString *)title { return nil; }
- (NSModalResponse)runModal
{
    questions++;
    return answer;
}
@end

static id standInAlloc(id self, SEL _cmd)
{
    return [ECAlert alloc];
}

// Darling asks before an explicit save overwrites with an alert panel that NSApp runs. Both are stood in for.
@interface ECPanel : NSObject
@end

@implementation ECPanel
- (id)initWithTitle:(NSString *)title message:(NSString *)message defaultButton:(NSString *)defaultButton
    alternateButton:(NSString *)alternateButton otherButton:(NSString *)otherButton sheet:(BOOL)sheet
{
    return self;
}
- (id)mainWindow { return nil; }
- (NSInteger)runModalForWindow:(id)window
{
    panels++;
    return panelAnswer;
}
@end

static id panelAlloc(id self, SEL _cmd)
{
    return [ECPanel alloc];
}

@interface ECDocument : NSDocument {
@public
    BOOL decided;
    BOOL mayClose;
    int told;
}
@end

static BOOL failWrite;

@implementation ECDocument
+ (BOOL)autosavesInPlace { return YES; }
- (NSData *)dataOfType:(NSString *)type error:(NSError **)error
{
    return failWrite ? nil : [@"ours" dataUsingEncoding: NSUTF8StringEncoding];
}
- (BOOL)readFromData:(NSData *)data ofType:(NSString *)type error:(NSError **)error { return YES; }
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

// macOS writes an explicit save over a change for a document that does not autosave in place.
@interface ECManualDocument : ECDocument
@end

@implementation ECManualDocument
+ (BOOL)autosavesInPlace { return NO; }
@end

static NSString *folder;
static NSString *const type = @"public.plain-text";

static BOOL save(ECDocument *document, NSString *path, NSSaveOperationType operation, NSError **error)
{
    return [document saveToURL: [NSURL fileURLWithPath: path] ofType: type forSaveOperation: operation error: error];
}

static ECDocument *editedDocument(NSString *name, NSString **path)
{
    *path = [folder stringByAppendingPathComponent: name];
    ECDocument *document = [[[ECDocument alloc] init] autorelease];
    expect(save(document, *path, NSSaveOperation, NULL), [name stringByAppendingString: @": first save"]);
    [document updateChangeCount: NSChangeDone];
    return document;
}

// Writes the file as another program would, with a date that differs whatever the resolution of the file system.
static void changeElsewhere(NSString *path, NSTimeInterval date)
{
    [@"theirs" writeToFile: path atomically: YES encoding: NSUTF8StringEncoding error: NULL];
    [[NSFileManager defaultManager]
        setAttributes: [NSDictionary dictionaryWithObject: [NSDate dateWithTimeIntervalSince1970: date]
                                                   forKey: NSFileModificationDate]
         ofItemAtPath: path error: NULL];
}

static BOOL holds(NSString *path, NSString *text)
{
    return [[NSString stringWithContentsOfFile: path encoding: NSUTF8StringEncoding error: NULL] isEqualToString: text];
}

static NSError *autosave(ECDocument *document)
{
    __block NSError *result = nil;
    __block BOOL called = NO;
    [document autosaveWithImplicitCancellability: NO completionHandler: ^(NSError *error) {
        called = YES;
        result = [error retain];
    }];
    waitFor(&called);
    printf("autosave error: %s %ld\n", result == nil ? "none" : [[result domain] UTF8String], (long) [result code]);
    expect(called, @"autosave: completion handler called");
    return [result autorelease];
}

static void close_(ECDocument *document, NSModalResponse response)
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

#ifndef ON_MACOS
// Writes that fail after touching a file. With half 1 the document's own writer leaves the file half written; with half 2
// another program replaces the file while that writer runs.
@interface ECHalfDocument : ECDocument {
@public
    int half;
}
@end

@implementation ECHalfDocument
- (BOOL)failHalfway:(NSString *)path
{
    if (half == 1) {
        [@"ha" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        [[NSFileManager defaultManager]
            setAttributes: [NSDictionary dictionaryWithObject: [NSDate dateWithTimeIntervalSince1970: 5000000]
                                                       forKey: NSFileModificationDate]
             ofItemAtPath: path error: NULL];
    } else {
        changeElsewhere(path, 6000000);
    }
    return NO;
}
- (BOOL)writeSafelyToURL:(NSURL *)url ofType:(NSString *)typeName forSaveOperation:(NSSaveOperationType)operation
    error:(NSError **)error
{
    if (half == 0)
        return [super writeSafelyToURL: url ofType: typeName forSaveOperation: operation error: error];
    if (error != NULL)
        *error = [NSError errorWithDomain: NSCocoaErrorDomain code: NSFileWriteOutOfSpaceError userInfo: nil];
    return [self failHalfway: [url path]];
}
- (BOOL)writeWithBackupToFile:(NSString *)path ofType:(NSString *)typeName saveOperation:(NSSaveOperationType)operation
{
    if (half == 0)
        return [super writeWithBackupToFile: path ofType: typeName saveOperation: operation];
    return [self failHalfway: path];
}
@end

static void failedWriteCases(void)
{
    SEL old = @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:);
    for (int oldPath = 0; oldPath < 2; oldPath++) {
        for (int half = 1; half <= 2; half++) {
            NSString *what = [NSString stringWithFormat: @"failed write %d, old path %d", half, oldPath];
            printf("step: %s\n", [what UTF8String]);
            NSString *path = [folder stringByAppendingPathComponent:
                [NSString stringWithFormat: @"half%d%d.txt", half, oldPath]];
            ECHalfDocument *document = [[[ECHalfDocument alloc] init] autorelease];
            if (oldPath && ![document respondsToSelector: old])
                continue;
            expect(save(document, path, NSSaveOperation, NULL), [what stringByAppendingString: @": first save"]);
            [document updateChangeCount: NSChangeDone];
            document->half = half;
            if (oldPath)
                [document saveToFile: path saveOperation: NSSaveOperation delegate: nil didSaveSelector: NULL
                    contextInfo: NULL];
            else
                expect(!save(document, path, NSAutosaveInPlaceOperation, NULL),
                    [what stringByAppendingString: @": fails"]);
            document->half = 0;
            if (half == 1)
                expect(autosave(document) == nil && holds(path, @"ours"),
                    [what stringByAppendingString: @": half written by us, autosave writes again"]);
            else
                expect(autosave(document) != nil && holds(path, @"theirs"),
                    [what stringByAppendingString: @": replaced by another program, still refused"]);
        }
    }
}

static void guardCases(void)
{
    // A date the application sets is not a change: the file still has the date of the last save.
    printf("step: %s\n", "a date set by the application");
    NSString *path;
    ECDocument *document = editedDocument(@"setdate.txt", &path);
    [document setFileModificationDate: [NSDate dateWithTimeIntervalSince1970: 500000]];
    expect(autosave(document) == nil && holds(path, @"ours"), @"a date set by the application: autosave writes");

    // The document's own file is the same file through a link, whichever side the link is on.
    for (int own = 0; own < 2; own++) {
        NSString *what = own ? @"the file URL is a link" : @"saved through a link";
        printf("step: %s\n", [what UTF8String]);
        document = editedDocument([NSString stringWithFormat: @"linked%d.txt", own], &path);
        NSString *link = [path stringByAppendingString: @".link.txt"];
        expect([[NSFileManager defaultManager] createSymbolicLinkAtPath: link withDestinationPath: path error: NULL],
            [what stringByAppendingString: @": link"]);
        if (own)
            [document setFileURL: [NSURL fileURLWithPath: link]];
        changeElsewhere(path, 1000000);
        NSError *error = nil;
        expect(!save(document, own ? path : link, NSAutosaveInPlaceOperation, &error) && [error code] == 67000,
            [what stringByAppendingString: @": refused"]);
        expect(holds(path, @"theirs"), [what stringByAppendingString: @": file kept"]);
    }
}
#endif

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
        [[NSTemporaryDirectory() stringByAppendingPathComponent: @"external.XXXXXX"] fileSystemRepresentation]);
    if (mkdtemp(name) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    folder = [NSString stringWithUTF8String: name];
    NSString *path;

    // The autosave of the timer.
    printf("step: %s\n", "autosave");
    ECDocument *document = editedDocument(@"autosave.txt", &path);
    changeElsewhere(path, 1000000);
    NSError *error = autosave(document);
    expect([[error domain] isEqualToString: NSCocoaErrorDomain] && [error code] == 67000,
        @"changed file: autosave fails");
    expect([[error localizedDescription] length] > 0, @"changed file: the error says why");
    expect(holds(path, @"theirs"), @"changed file: autosave keeps it");
    expect([document isDocumentEdited], @"changed file: still edited");
    error = nil;
    expect(!save(document, path, NSAutosaveInPlaceOperation, &error) && error != nil, @"changed file: save in place");

#ifndef ON_MACOS
    // Closing asks, and the answer is obeyed.
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 1 && document->decided && !document->mayClose, @"changed file: close asks, Cancel keeps");
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 1 && document->decided && document->mayClose, @"changed file: can be closed without saving");
    expect(holds(path, @"theirs"), @"changed file: closing keeps it");
#endif

    // Clearing the change count does not accept the other program's file.
    [document updateChangeCount: NSChangeCleared];
    [document updateChangeCount: NSChangeDone];
    expect(autosave(document) != nil && holds(path, @"theirs"), @"changed file: cleared count, still kept");

#ifndef ON_MACOS
    SEL timer = NSSelectorFromString(@"_autosaveAfterDelay");
    // The timer's autosave says so, once until the file is saved or reverted. The method is private to Darling.
    if ([document respondsToSelector: timer]) {
        printf("step: %s\n", "timer");
        [document performSelector: timer];
        [document performSelector: timer];
        settle();
        expect(document->told == 1, @"timer: told once");
        changeElsewhere(path, 2000000);
        [document performSelector: timer];
        settle();
        expect(document->told == 1, @"timer: no second report before a save or revert");
        expect(holds(path, @"theirs"), @"timer: file kept");
    }

    // Save in the question on closing asks again before it overwrites.
    Class panel = NSClassFromString(@"NSAlertPanel");
    SEL make = NSSelectorFromString(@"initWithTitle:message:defaultButton:alternateButton:otherButton:sheet:");
    if ([panel instancesRespondToSelector: make]
        && class_addMethod(object_getClass(panel), @selector(alloc), (IMP) panelAlloc, "@@:")) {
        printf("step: %s\n", "save on close");
        id application = NSApp;
        NSApp = (id) [[[ECPanel alloc] init] autorelease];
        panelAnswer = NSAlertDefaultReturn;
        close_(document, NSAlertFirstButtonReturn);
        expect(panels == 1 && document->decided && !document->mayClose, @"Save, then Don't Save: stays open");
        expect(holds(path, @"theirs") && [document isDocumentEdited], @"Save, then Don't Save: both kept");
        // A save that fails after the user agreed does not hide the change.
        panelAnswer = NSAlertAlternateReturn;
        failWrite = YES;
        close_(document, NSAlertFirstButtonReturn);
        failWrite = NO;
        expect(panels == 2 && document->decided && !document->mayClose, @"failed save: stays open");
        expect(autosave(document) != nil && holds(path, @"theirs"), @"failed save: autosave still refused");
        // A later Don't Save takes the earlier consent back.
        panelAnswer = NSAlertDefaultReturn;
        close_(document, NSAlertFirstButtonReturn);
        expect(panels == 3 && !save(document, path, NSSaveOperation, NULL) && holds(path, @"theirs"),
            @"Don't Save after a failed save: a direct save is refused");
        panelAnswer = NSAlertAlternateReturn;
        close_(document, NSAlertFirstButtonReturn);
        expect(panels == 4 && document->decided && document->mayClose, @"Save, then Save: closes");
        expect(holds(path, @"ours"), @"Save, then Save: written");
        // The consent is for the version the question was about, not for a later one.
        NSString *other;
        ECDocument *consenting = editedDocument(@"consent.txt", &other);
        changeElsewhere(other, 1000000);
        panelAnswer = NSAlertAlternateReturn;
        failWrite = YES;
        [consenting saveDocumentWithDelegate: nil didSaveSelector: NULL contextInfo: NULL];
        failWrite = NO;
        expect(panels == 5 && holds(other, @"theirs"), @"consent: asked, and the save failed");
        changeElsewhere(other, 2000000);
        expect(!save(consenting, other, NSSaveOperation, NULL) && holds(other, @"theirs"),
            @"consent: a later change is not covered");
        NSApp = application;
        changeElsewhere(path, 3000000);
        [document updateChangeCount: NSChangeDone];
    }
#endif

    // Revert reads the other program's file, and autosaving works again.
    expect([document revertToContentsOfURL: [NSURL fileURLWithPath: path] ofType: type error: NULL], @"revert");
    [document updateChangeCount: NSChangeDone];
    expect(autosave(document) == nil && holds(path, @"ours"), @"after revert: autosave");
    changeElsewhere(path, 4000000);
    [document updateChangeCount: NSChangeDone];
#ifndef ON_MACOS
    if ([document respondsToSelector: timer]) {
        int before = document->told; // the failed save on closing reported too
        [document performSelector: timer];
        settle();
        expect(document->told == before + 1, @"timer: told again after the revert");
    }
#endif

    // An explicit save without the question is refused too.
    printf("step: %s\n", "explicit save");
    document = editedDocument(@"explicit.txt", &path);
    changeElsewhere(path, 1000000);
    error = nil;
    BOOL written = save(document, path, NSSaveOperation, &error);
    printf("save over a change: returned %d, error %s %ld, ours %d\n", written,
        error == nil ? "none" : [[error domain] UTF8String], (long) [error code], holds(path, @"ours"));
    expect(!written && [[error domain] isEqualToString: NSCocoaErrorDomain] && [error code] == 67000,
        @"explicit save over a change: fails");
    expect(holds(path, @"theirs") && [document isDocumentEdited], @"explicit save over a change: both kept");
#ifndef ON_MACOS
    if ([document respondsToSelector: @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:)]) {
        [document saveToFile: path saveOperation: NSSaveOperation delegate: nil didSaveSelector: NULL contextInfo: NULL];
        expect(holds(path, @"theirs") && [document isDocumentEdited], @"saveToFile: over a change: both kept");
    }
#endif

    // Saving to another file overwrites nothing of the changed one.
    NSString *other = [folder stringByAppendingPathComponent: @"other.txt"];
    expect(save(document, other, NSSaveOperation, NULL) && holds(other, @"ours"), @"Save to another file: written");
    expect(holds(path, @"theirs"), @"Save to another file: the changed one kept");

    printf("step: %s\n", "manual document");
    ECDocument *manual = [[[ECManualDocument alloc] init] autorelease];
    path = [folder stringByAppendingPathComponent: @"manual.txt"];
    expect(save(manual, path, NSSaveOperation, NULL), @"manual: first save");
    [manual updateChangeCount: NSChangeDone];
    changeElsewhere(path, 1000000);
    expect(save(manual, path, NSSaveOperation, NULL) && holds(path, @"ours"), @"manual: explicit save writes");

    // A file nobody else touched is saved on closing, without a question.
    printf("step: %s\n", "unchanged file");
    document = editedDocument(@"close.txt", &path);
    [@"stale" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
    [document setFileModificationDate: [[[NSFileManager defaultManager] attributesOfItemAtPath: path error: NULL]
        fileModificationDate]];
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 0 && document->decided && document->mayClose, @"unchanged file: closes without asking");
    expect(holds(path, @"ours"), @"unchanged file: saved on close");

    // No recorded date: nothing says that the file changed.
    printf("step: %s\n", "no date");
    document = editedDocument(@"nodate.txt", &path);
    changeElsewhere(path, 1000000);
    [document setFileModificationDate: nil];
    expect(autosave(document) == nil && holds(path, @"ours"), @"no date: autosave writes");
#ifndef ON_MACOS
    // Nor does an explicit save ask. NSApp is nil again here, and a message to it would answer "Save" without counting,
    // so the panel's stand-in takes its place.
    changeElsewhere(path, 2000000);
    [document setFileModificationDate: nil];
    [document updateChangeCount: NSChangeDone];
    int asked = panels;
    id application = NSApp;
    NSApp = (id) [[[ECPanel alloc] init] autorelease];
    [document saveDocumentWithDelegate: nil didSaveSelector: NULL contextInfo: NULL];
    settle();
    NSApp = application;
    expect(panels == asked && holds(path, @"ours"), @"no date: explicit save writes without asking");
#endif

#ifdef ON_MACOS
    // What macOS does on closing a document whose file changed: only printed.
    printf("step: %s\n", "close over a change");
    document = editedDocument(@"closechanged.txt", &path);
    changeElsewhere(path, 1000000);
    close_(document, NSAlertThirdButtonReturn);
    printf("close over a change: file ours %d, theirs %d, edited %d\n", holds(path, @"ours"), holds(path, @"theirs"),
        [document isDocumentEdited]);
#endif

#ifndef ON_MACOS
    failedWriteCases();
    guardCases();
#endif

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
