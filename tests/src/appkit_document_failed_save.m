// CFLAGS: -framework Cocoa
// An NSDocument whose save fails while it closes must say so and offer a way out, also when the application quits:
// -terminate: closes the documents through -closeAllDocumentsWithDelegate:didCloseAllSelector:contextInfo:, which is
// what this calls. The question (Save As, Cancel, Don't Save) and the one report of a failing autosave are our design.
// No window is made: stand-ins answer for NSAlert, the save panel and, for the sheet, the window. Not covered: a real
// sheet on a real window.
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
static BOOL askedOnMainThread;
// An editor that appears while the question is up.
static NSDocument *editing;
static id lateEditor;
// The sheet that was begun and not yet ended.
static id sheetDelegate;
static SEL sheetSelector;
static void *sheetContext;
static int sheets;
// The save panel.
static NSString *panelPath;
static NSModalResponse panelAnswer;
static int panelRuns;
// The older alert panel, which NSApp runs.
static NSInteger runAnswer;
static char marker; // its address is the context every question must hand back

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

// Until something is counted, and a little longer so that a second answer shows.
static void waitFor(const int *count)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
    while (!*(volatile const int *) count && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.2]];
}

// A document that autosaves in place starts to save after the method has returned.
static void settle(void)
{
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]];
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
    askedOnMainThread = [NSThread isMainThread];
    [editing objectDidBeginEditing: lateEditor];
    return answer;
}
- (void)beginSheetModalForWindow:(id)window modalDelegate:(id)delegate didEndSelector:(SEL)selector
    contextInfo:(void *)info
{
    sheets++;
    sheetDelegate = delegate;
    sheetSelector = selector;
    sheetContext = info;
}
@end

// A visible window, with or without a sheet of its own.
@interface FSWindow : NSObject {
@public
    id sheet;
    int closes;
}
@end

@implementation FSWindow
- (void)close { closes++; }
- (BOOL)isVisible { return YES; }
- (id)attachedSheet { return sheet; }
@end

@interface FSPanel : NSObject
@end

@implementation FSPanel
- (void)setRequiredFileType:(NSString *)extension {}
- (void)setDirectory:(NSString *)directory {}
- (void)setNameFieldStringValue:(NSString *)name {}
- (NSInteger)runModal
{
    panelRuns++;
    return panelAnswer;
}
- (NSString *)filename { return panelPath; }
- (NSURL *)URL { return [NSURL fileURLWithPath: panelPath]; }
@end

@interface FSRunPanel : NSObject
@end

@implementation FSRunPanel
- (id)initWithTitle:(NSString *)title message:(NSString *)message defaultButton:(NSString *)defaultButton
    alternateButton:(NSString *)alternateButton otherButton:(NSString *)otherButton sheet:(BOOL)sheet
{
    return self;
}
- (id)mainWindow { return nil; }
- (NSInteger)runModalForWindow:(id)window { return runAnswer; }
@end

static id standInRunPanel(id self, SEL _cmd)
{
    return [FSRunPanel alloc];
}

static id standInPanel(id self, SEL _cmd)
{
    return [[[FSPanel alloc] init] autorelease];
}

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
    int decided;
    BOOL mayClose;
    void *context;
    NSString *text;
    BOOL realPanel;
    BOOL refusesPanel;
    id window;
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
        return [(text != nil ? text : @"new") dataUsingEncoding: NSUTF8StringEncoding];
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
    if (realPanel) {
        [super runModalSavePanelForSaveOperation: operation delegate: delegate didSaveSelector: selector
            contextInfo: info];
        return;
    }
    fails = NO;
    [self saveToURL: [NSURL fileURLWithPath: [[[self fileURL] path] stringByAppendingString: @".as.txt"]] ofType: type
        forSaveOperation: operation delegate: delegate didSaveSelector: selector contextInfo: info];
}
- (void)document:(NSDocument *)document shouldClose:(BOOL)shouldClose contextInfo:(void *)info
{
    decided++;
    mayClose = shouldClose;
    context = info;
}
- (BOOL)prepareSavePanel:(NSSavePanel *)panel { return !refusesPanel; }
- (NSWindow *)windowForSheet { return window; }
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

// An editor holding what was typed, as a bound text field does.
@interface FSEditor : NSObject {
@public
    FSDocument *document;
    BOOL refuses;
    int commits;
}
@end

@implementation FSEditor
- (BOOL)commitEditing
{
    commits++;
    if (refuses)
        return NO;
    document->text = @"typed";
    [document updateChangeCount: NSChangeDone];
    [document objectDidEndEditing: self];
    return YES;
}
@end

// What Darling's binder of a bound text field needs of its control and of the window: taking the focus away ends the
// editing, and the undo manager has no group open unless the test opens one.
@interface FSBoundField : NSObject {
@public
    FSDocument *document;
    id binder;
    NSUndoManager *undo;
    BOOL noWindow;
}
@end

@implementation FSBoundField
- (id)window { return noWindow ? nil : self; }
- (id)windowController { return self; }
- (id)document { return document; }
- (id)valueForKeyPath:(NSString *)path { return nil; } // a bound value that is empty
- (id)_replacementKeyPathForBinding:(id)binding { return nil; }
- (NSUndoManager *)undoManager { return undo; }
- (BOOL)makeFirstResponder:(id)responder
{
    document->text = @"typed";
    [document updateChangeCount: NSChangeDone];
    [document objectDidEndEditing: binder];
    return YES;
}
@end

// A writer that takes over the whole safe write of a document that autosaves in place, and fails without saying why.
@interface FSSilentInPlaceDocument : FSDocument
@end

@implementation FSSilentInPlaceDocument
- (BOOL)writeSafelyToURL:(NSURL *)url ofType:(NSString *)typeName forSaveOperation:(NSSaveOperationType)operation
    error:(NSError **)error
{
    return !fails && [super writeSafelyToURL: url ofType: typeName forSaveOperation: operation error: error];
}
@end

// An autosave that calls its handler on another thread.
@interface FSBackgroundDocument : FSDocument
@end

@implementation FSBackgroundDocument
- (void)autosaveWithImplicitCancellability:(BOOL)cancellable completionHandler:(void (^)(NSError *))handler
{
    NSError *error = [NSError errorWithDomain: NSCocoaErrorDomain code: NSFileWriteUnknownError userInfo: nil];
    dispatch_async(dispatch_get_global_queue(0, 0), ^{
        handler(error);
    });
}
@end

@interface FSQuit : NSObject {
@public
    int done;
    BOOL closedAll;
    void *context;
}
@end

@implementation FSQuit
- (void)documentController:(NSDocumentController *)controller didCloseAll:(BOOL)didCloseAll contextInfo:(void *)info
{
    done++;
    closedAll = didCloseAll;
    context = info;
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
    [asked release];
    [explained release];
    asked = explained = nil;
    document->decided = 0;
    document->context = NULL;
    [document canCloseDocumentWithDelegate: document
                       shouldCloseSelector: @selector(document:shouldClose:contextInfo:)
                               contextInfo: &marker];
    waitFor(&document->decided);
    printf("close: %d questions, decided %d, may close %d\n", questions, document->decided, document->mayClose);
}

// The document's delegate was told once, with this answer and the context it gave.
static BOOL decidedOnce(FSDocument *document, BOOL mayClose)
{
    return document->decided == 1 && document->mayClose == mayClose && document->context == &marker;
}

static FSEditor *editorOf(FSDocument *document, BOOL refuses)
{
    FSEditor *editor = [[[FSEditor alloc] init] autorelease];
    editor->document = document;
    editor->refuses = refuses;
    return editor;
}

// Save As through the real method, with the stand-in panel.
static void panelCases(void)
{
    NSString *path = [folder stringByAppendingPathComponent: @"panel.txt"];
    struct { NSString *name; NSModalResponse panel; BOOL refuses; BOOL fails; int runs; int told; } cases[] = {
        { @"cancelled", 0, NO, NO, 1, 0 },
        { @"refused", 1, YES, NO, 0, 0 },
        { @"failing", 1, NO, YES, 1, 1 },
    };
    for (int i = 0; i < 3; i++) {
        printf("step: Save As %s\n", [cases[i].name UTF8String]);
        FSDocument *document = editedDocument([FSDocument class], path, YES);
        document->realPanel = YES;
        document->refusesPanel = cases[i].refuses;
        panelAnswer = cases[i].panel;
        panelPath = cases[i].fails ? [folder stringByAppendingPathComponent: @"missing/as.txt"]
            : [folder stringByAppendingPathComponent: @"never.txt"];
        panelRuns = 0;
        close_(document, NSAlertFirstButtonReturn);
        expect(decidedOnce(document, NO),
            [NSString stringWithFormat: @"Save As %@: answered once, stays open", cases[i].name]);
        expect(panelRuns == cases[i].runs && document->told == cases[i].told && holds(path, @"old"),
            [NSString stringWithFormat: @"Save As %@: nothing written", cases[i].name]);
    }

    // A new document, and a quitting application.
    printf("step: %s\n", "a new document, panel refused");
    FSDocument *untitled = [[[FSDocument alloc] init] autorelease];
    untitled->realPanel = untitled->refusesPanel = YES;
    [untitled updateChangeCount: NSChangeDone];
    close_(untitled, NSAlertFirstButtonReturn);
    expect(decidedOnce(untitled, NO), @"refused, new document: answered once");
    NSDocumentController *controller = [NSDocumentController sharedDocumentController];
    [controller addDocument: untitled];
    FSQuit *quit = [[[FSQuit alloc] init] autorelease];
    [controller closeAllDocumentsWithDelegate: quit
                          didCloseAllSelector: @selector(documentController:didCloseAll:contextInfo:)
                                  contextInfo: &marker];
    waitFor(&quit->done);
    expect(quit->done == 1 && !quit->closedAll && quit->context == &marker, @"refused, quit: answered once");
    [controller removeDocument: untitled];
}

static void editorCases(void)
{
    printf("step: %s\n", "editors, saved in place on close");
    NSString *path = [folder stringByAppendingPathComponent: @"editor.txt"];
    FSDocument *document = editedDocument([FSDocument class], path, NO);
    [document objectDidBeginEditing: editorOf(document, NO)];
    close_(document, NSAlertThirdButtonReturn);
    expect(decidedOnce(document, YES) && holds(path, @"typed"), @"editors: what was typed is saved on close");
    document = editedDocument([FSDocument class], path, NO);
    [document objectDidBeginEditing: editorOf(document, YES)];
    close_(document, NSAlertFirstButtonReturn);
    expect(questions == 1 && [explained rangeOfString: @"cannot be accepted"].length > 0,
        @"editors: a refusal is asked about");
    expect(decidedOnce(document, NO) && holds(path, @"old"), @"editors: Cancel keeps it open");
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 1 && decidedOnce(document, YES) && holds(path, @"old"), @"editors: can be closed without saving");

    printf("step: %s\n", "editors, Save");
    document = editedDocument([FSManualDocument class], path, NO);
    [document objectDidBeginEditing: editorOf(document, YES)];
    close_(document, NSAlertFirstButtonReturn);
    expect(decidedOnce(document, NO) && holds(path, @"old") && [document isDocumentEdited],
        @"editors: Save does not leave out what was typed");

    SEL timer = NSSelectorFromString(@"_autosaveAfterDelay");
    if ([FSDocument instancesRespondToSelector: timer]) {
        printf("step: %s\n", "editors, timer");
        document = editedDocument([FSDocument class], path, NO);
        FSEditor *typing = editorOf(document, NO);
        [document objectDidBeginEditing: typing];
        [document performSelector: timer];
        expect(typing->commits == 0 && document->text == nil, @"timer: the text stays in the field");
    }

    printf("step: %s\n", "a bound text field");
    for (int open = 0; open < 2; open++) {
        document = editedDocument([FSDocument class], path, NO);
        FSBoundField *field = [[[FSBoundField alloc] init] autorelease];
        field->document = document;
        field->undo = [[[NSUndoManager alloc] init] autorelease];
        [field->undo setGroupsByEvent: NO];
        if (open)
            [field->undo beginUndoGrouping];
        field->binder = [[[NSClassFromString(@"_NSTextFieldBinder") alloc] init] autorelease];
        [field->binder performSelector: @selector(setSource:) withObject: field];
        [document objectDidBeginEditing: field->binder];
        BOOL raised = NO;
        @try {
            close_(document, NSAlertThirdButtonReturn);
        } @catch (NSException *exception) {
            raised = YES;
        }
        expect(field->binder != nil && !raised && decidedOnce(document, YES) && holds(path, @"typed"),
            open ? @"bound field, open undo group: saved on close" : @"bound field, no undo group: saved on close");
        expect([field->undo groupingLevel] == open,
            open ? @"bound field: the open group stays one" : @"bound field: no group is left open");
    }

    printf("step: %s\n", "editors, Save As after a failed save");
    for (int refuses = 0; refuses < 2; refuses++) {
        document = editedDocument([FSDocument class], path, YES);
        editing = document;
        lateEditor = editorOf(document, refuses);
        close_(document, NSAlertFirstButtonReturn);
        editing = nil;
        if (refuses)
            expect(questions == 2 && decidedOnce(document, NO) && document->panels == 0,
                @"editors: a refusal stops Save As");
        else
            expect(decidedOnce(document, YES) && holds([path stringByAppendingString: @".as.txt"], @"typed"),
                @"editors: what was typed is saved as");
    }
}

// The document window is a stand-in; the sheet is ended by hand.
static void sheetCases(void)
{
    printf("step: %s\n", "sheet");
    NSString *path = [folder stringByAppendingPathComponent: @"sheet.txt"];
    FSWindow *window = [[[FSWindow alloc] init] autorelease];
    FSDocument *document = editedDocument([FSDocument class], path, YES);
    document->window = window;
    sheets = 0;
    close_(document, NSAlertSecondButtonReturn);
    expect(sheets == 1 && questions == 0 && document->decided == 0, @"sheet: the question is a sheet");
    if (sheets == 1) {
        void (*end)(id, SEL, id, NSInteger, void *) =
            (void (*)(id, SEL, id, NSInteger, void *)) [sheetDelegate methodForSelector: sheetSelector];
        end(sheetDelegate, sheetSelector, nil, NSAlertThirdButtonReturn, sheetContext);
        expect(decidedOnce(document, YES), @"sheet: Don't Save closes");
    }
    window->sheet = window;
    sheets = 0;
    close_(document, NSAlertSecondButtonReturn);
    expect(sheets == 0 && questions == 1 && decidedOnce(document, NO), @"sheet: no second sheet on a window");
}

// A field that has left its window, and one that was empty when its editing began.
static void goneAndEmptyFields(void)
{
    printf("step: %s\n", "a bound field without a window, and an empty one");
    NSString *path = [folder stringByAppendingPathComponent: @"field.txt"];
    FSDocument *document = editedDocument([FSDocument class], path, NO);
    FSBoundField *field = [[[FSBoundField alloc] init] autorelease];
    field->document = document;
    field->noWindow = YES;
    field->binder = [[[NSClassFromString(@"_NSTextFieldBinder") alloc] init] autorelease];
    [field->binder performSelector: @selector(setSource:) withObject: field];
    [document objectDidBeginEditing: field->binder];
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 0 && decidedOnce(document, YES), @"bound field without a window: closes");

    document = [[[FSDocument alloc] init] autorelease];
    field = [[[FSBoundField alloc] init] autorelease];
    field->document = document;
    field->binder = [[[NSClassFromString(@"_NSTextFieldBinder") alloc] init] autorelease];
    [field->binder performSelector: @selector(setSource:) withObject: field];
    [field->binder performSelector: @selector(textDidBeginEditing:) withObject: nil];
    expect([document isDocumentEdited], @"bound field, empty: registered while editing");
    [field->binder performSelector: @selector(textDidEndEditing:) withObject: nil];
    expect(![document isDocumentEdited], @"bound field, empty: unregistered after editing");
}

// -windowShouldClose: and its sheet, answered "save": the window closes only if the save succeeded. Closing is either
// the answer YES or -close sent to the window.
static void windowCases(void)
{
    Class panel = NSClassFromString(@"NSAlertPanel");
    SEL make = NSSelectorFromString(@"initWithTitle:message:defaultButton:alternateButton:otherButton:sheet:");
    if (![panel instancesRespondToSelector: make]
        || !class_addMethod(object_getClass(panel), @selector(alloc), (IMP) standInRunPanel, "@@:"))
        return;
    printf("step: %s\n", "close window");
    id application = NSApp;
    NSApp = (id) [[[FSRunPanel alloc] init] autorelease];
    runAnswer = NSAlertDefaultReturn;
    NSString *path = [folder stringByAppendingPathComponent: @"window.txt"];
    struct { NSString *name; BOOL fails; BOOL refuses; int closes; } cases[] = {
        { @"saved", NO, NO, 1 }, { @"failed save", YES, NO, 0 }, { @"refusing field", NO, YES, 0 },
    };
    SEL ask = NSSelectorFromString(@"windowShouldClose:");
    SEL ended = NSSelectorFromString(@"didEndShouldCloseSheet:returnCode:contextInfo:");
    for (int sheet = 0; sheet < 2; sheet++) {
        for (int i = 0; i < 3; i++) {
            FSDocument *document = editedDocument([FSDocument class], path, cases[i].fails);
            if (cases[i].refuses)
                [document objectDidBeginEditing: editorOf(document, YES)];
            FSWindow *window = [[[FSWindow alloc] init] autorelease];
            int closes = 0;
            if (sheet && [document respondsToSelector: ended]) {
                void (*end)(id, SEL, id, int, void *) =
                    (void (*)(id, SEL, id, int, void *)) [document methodForSelector: ended];
                end(document, ended, nil, NSAlertDefaultReturn, window);
            } else if (!sheet && [document respondsToSelector: ask]) {
                BOOL (*should)(id, SEL, id) = (BOOL (*)(id, SEL, id)) [document methodForSelector: ask];
                closes = should(document, ask, window) ? 1 : 0;
            }
            closes += window->closes;
            expect(closes == cases[i].closes, [NSString stringWithFormat: @"close %@, %@: %@",
                sheet ? @"sheet" : @"alert", cases[i].name, cases[i].closes ? @"closes" : @"stays open"]);
        }
    }
    NSApp = application;
}

// A window controller of an application that ends text editing while its window closes.
@interface FSController : NSWindowController {
@public
    FSWindow *shown;
}
@end

@implementation FSController
- (BOOL)isWindowLoaded { return shown != nil; }
- (NSWindow *)window { return (NSWindow *) shown; }
- (void)setDocumentEdited:(BOOL)edited {}
- (void)showWindow:(id)sender {}
- (void)close { [[self document] updateChangeCount: NSChangeDone]; }
@end

static void wait_(NSTimeInterval time)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: time];
    while ([limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
}

// Closed without saving: the edit an application commits while the window closes must not be autosaved afterwards. Shown
// again, by either way, the document autosaves.
static void closedCases(void)
{
    NSDocumentController *controller = [NSDocumentController sharedDocumentController];
    NSTimeInterval delay = [controller autosavingDelay];
    [controller setAutosavingDelay: 0.05];
    for (int again = 0; again < 2; again++) {
        NSString *what = again ? @"closed, a controller added" : @"closed, shown";
        printf("step: %s\n", [what UTF8String]);
        NSString *path = [folder stringByAppendingPathComponent: [NSString stringWithFormat: @"closed%d.txt", again]];
        FSDocument *document = editedDocument([FSDocument class], path, NO);
        [document addWindowController: [[[FSController alloc] initWithWindow: nil] autorelease]];
        [document close];
        wait_(0.5);
        expect(holds(path, @"old"), [what stringByAppendingString: @": nothing is autosaved"]);
        if (again)
            [document addWindowController: [[[FSController alloc] initWithWindow: nil] autorelease]];
        else
            [document showWindows];
        [document updateChangeCount: NSChangeDone];
        wait_(0.5);
        expect(holds(path, @"new"), [what stringByAppendingString: @": autosaves again"]);
        [document close];
    }
    [controller setAutosavingDelay: delay];
}

// The one report of a failing autosave does not come up on top of a sheet, and comes once the sheet is gone.
static void reportOverSheetCases(void)
{
    SEL timer = NSSelectorFromString(@"_autosaveAfterDelay");
    if (![FSDocument instancesRespondToSelector: timer])
        return;
    printf("step: %s\n", "a failing autosave while a sheet is up");
    NSString *path = [folder stringByAppendingPathComponent: @"report.txt"];
    FSDocument *document = editedDocument([FSDocument class], path, YES);
    FSWindow *window = [[[FSWindow alloc] init] autorelease];
    window->sheet = window;
    FSController *controller = [[[FSController alloc] initWithWindow: nil] autorelease];
    controller->shown = window;
    [document addWindowController: controller];
    [document performSelector: timer];
    wait_(0.2);
    expect(document->told == 0, @"sheet up: the failing autosave is not reported");
    window->sheet = nil;
    [document performSelector: timer];
    wait_(0.2);
    expect(document->told == 1, @"sheet gone: reported");
    controller->shown = nil;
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
    quit->done = 0;
    quit->context = NULL;
    [controller closeAllDocumentsWithDelegate: quit
                          didCloseAllSelector: @selector(documentController:didCloseAll:contextInfo:)
                                  contextInfo: &marker];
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
    class_replaceMethod(object_getClass([NSSavePanel class]), @selector(savePanel), (IMP) standInPanel, "@@:");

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
    expect(questions == 1 && decidedOnce(document, NO), @"failed save: Cancel keeps it open");
    expect([asked hasPrefix: @"Saving "], @"failed save: the question says so");
    expect([explained isEqualToString: reason], @"failed save: the error's text is shown");
    expect([document isDocumentEdited] && holds(path, @"old"), @"failed save: Cancel keeps both");
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 1 && decidedOnce(document, YES), @"failed save: Don't Save closes");
    expect(holds(path, @"old"), @"failed save: Don't Save leaves the file");
    close_(document, NSAlertFirstButtonReturn);
    expect(document->panels == 1 && document->panelOperation == NSSaveAsOperation, @"failed save: Save As asks where");
    expect(decidedOnce(document, YES), @"failed save: Save As closes");
    expect(holds([path stringByAppendingString: @".as.txt"], @"new") && holds(path, @"old"), @"Save As: written");

    printf("step: %s\n", "a cancelled save, closed");
    document = editedDocument([FSDocument class], path, YES);
    document->failureCode = NSUserCancelledError;
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 0 && decidedOnce(document, NO), @"cancelled save: no question, stays open");

    printf("step: %s\n", "no autosaving in place");
    document = editedDocument([FSManualDocument class], path, YES);
    close_(document, NSAlertFirstButtonReturn);
    expect(questions == 1 && [asked rangeOfString: @"save the changes"].length > 0, @"manual: today's question");
    expect(document->told == 1 && decidedOnce(document, NO), @"manual: failed Save is reported");

    printf("step: %s\n", "a save without an error");
    document = editedDocument([FSSilentDocument class], path, YES);
    close_(document, NSAlertFirstButtonReturn);
    expect(document->told == 1 && [document->toldReason length] > 0, @"a save without an error: presents one");
    expect(decidedOnce(document, NO) && holds(path, @"old"), @"a save without an error: stays open");

    printf("step: %s\n", "a save without an error, in place");
    document = editedDocument([FSSilentInPlaceDocument class], path, YES);
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 1 && [asked hasPrefix: @"Saving "] && [explained length] > 0,
        @"a save without an error, in place: asks");
    expect(decidedOnce(document, NO) && holds(path, @"old"), @"a save without an error, in place: stays open");

    printf("step: %s\n", "a handler on another thread");
    document = editedDocument([FSBackgroundDocument class], path, NO);
    askedOnMainThread = NO;
    close_(document, NSAlertSecondButtonReturn);
    expect(questions == 1 && askedOnMainThread && decidedOnce(document, NO), @"another thread: asked on the main one");

    panelCases();
    editorCases();
    sheetCases();
    goneAndEmptyFields();
    closedCases();
    reportOverSheetCases();
    windowCases();

    // A real failure that depends on no permission: the folder is gone.
    printf("step: %s\n", "the folder is gone");
    NSString *gone = [folder stringByAppendingPathComponent: @"gone"];
    [[NSFileManager defaultManager] createDirectoryAtPath: gone withIntermediateDirectories: NO attributes: nil
        error: NULL];
    path = [gone stringByAppendingPathComponent: @"gone.txt"];
    document = editedDocument([FSDocument class], path, NO);
    expect([[NSFileManager defaultManager] removeItemAtPath: gone error: NULL], @"folder gone: removed");
    close_(document, NSAlertThirdButtonReturn);
    expect(questions == 1 && [asked hasPrefix: @"Saving "] && decidedOnce(document, YES),
        @"folder gone: asked, Don't Save closes");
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
        settle();
        expect(document->told == 1, @"timer: a failing autosave is reported once");
        document->fails = NO;
        [document performSelector: timer];
        settle();
        expect(document->told == 1 && ![document isDocumentEdited], @"timer: a good autosave says nothing");
        document->fails = YES;
        [document updateChangeCount: NSChangeDone];
        [document performSelector: timer];
        settle();
        expect(document->told == 2, @"timer: reported again after a save");
    }

    FSQuit *quit = [[[FSQuit alloc] init] autorelease];
    NSString *good = [folder stringByAppendingPathComponent: @"good.txt"];
    path = [folder stringByAppendingPathComponent: @"bad.txt"];

    printf("step: %s\n", "quit, Cancel");
    FSDocument *fine = editedDocument([FSDocument class], good, NO);
    document = editedDocument([FSDocument class], path, YES);
    closeAll(fine, document, NSAlertSecondButtonReturn, quit);
    expect(questions == 1 && quit->done == 1 && !quit->closedAll && quit->context == &marker, @"quit: Cancel stops it");
    expect([[[NSDocumentController sharedDocumentController] documents] count] == 2, @"quit: both still open");

    printf("step: %s\n", "quit, Don't Save");
    closeAll(fine, document, NSAlertThirdButtonReturn, quit);
    expect(questions == 1 && quit->done == 1 && quit->closedAll && quit->context == &marker, @"quit: Don't Save lets it go on");
    expect(holds(good, @"new") && holds(path, @"old"), @"quit: the other one saved, the failing one's file kept");

    // The failing document second in turn.
    printf("step: %s\n", "quit, the failing one last");
    fine = editedDocument([FSDocument class], good, NO);
    document = editedDocument([FSDocument class], path, YES);
    closeAll(document, fine, NSAlertSecondButtonReturn, quit);
    expect(questions == 1 && quit->done == 1 && !quit->closedAll && holds(good, @"new"), @"quit: the good one closed first");
    expect([[[NSDocumentController sharedDocumentController] documents] containsObject: document],
        @"quit: the failing one still open");

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
