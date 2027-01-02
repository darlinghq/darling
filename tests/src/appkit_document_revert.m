// CFLAGS: -framework Cocoa
// File > Revert on an NSDocument that implements only one of the modern reading methods reads the file again, empties
// the undo stack as macOS does after a read that succeeded (hosted run 53104916576), and an
// override of the old revert method still works, also when it calls super. The question is answered by stand-ins for
// the alert panel and NSApp, so no window server is needed.
// https://developer.apple.com/documentation/appkit/nsdocument/reverttosaved(_:)
#import <Cocoa/Cocoa.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;
static NSInteger answer;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

// A step that raises is a failure of its own, and the steps after it still run.
static NSString *step;

static void begin(NSString *name)
{
    step = name;
    printf("step: %s\n", [name UTF8String]);
}

static void threw(id exception)
{
    expect(NO, [NSString stringWithFormat: @"%@: exception: %@", step, exception]);
}

@interface RVPanel : NSObject
@end

@implementation RVPanel
- (id)initWithTitle:(NSString *)title message:(NSString *)message defaultButton:(NSString *)defaultButton
    alternateButton:(NSString *)alternateButton otherButton:(NSString *)otherButton sheet:(BOOL)sheet
{
    return self;
}
- (id)mainWindow { return nil; }
// The shared document controller asks for it when it is first made, to list the recent documents.
- (id)mainMenu { return nil; }
- (NSInteger)runModalForWindow:(id)window { return answer; }
@end

static id standInAlloc(id self, SEL _cmd)
{
    return [RVPanel alloc];
}

@interface RVDocument : NSDocument {
@public
    NSString *text;
    BOOL fails;
    int told;
    int oldCalls;
    int newCalls;
    int readCalls;
    NSString *shown; // the presented error's text
    NSInteger shownCode;
}
- (void)bringBack:(NSString *)earlier;
- (void)revertFrom:(NSString *)path;
- (void)planRevert:(NSString *)path;
- (void)failUndo:(id)ignored;
- (void)swapText:(NSString *)earlier;
@end

@implementation RVDocument
- (void)bringBack:(NSString *)earlier { text = [earlier copy]; }
- (void)failUndo:(id)ignored { [NSException raise: @"RVException" format: @"the test's action raises"]; }
- (void)swapText:(NSString *)earlier
{
    [[self undoManager] registerUndoWithTarget: self selector: @selector(swapText:) object: text];
    text = [earlier copy];
}
// An undo action that registers its inverse and then reverts.
- (void)planRevert:(NSString *)path
{
    [[self undoManager] registerUndoWithTarget: self selector: @selector(revertFrom:) object: path];
}
- (void)revertFrom:(NSString *)path
{
    [[self undoManager] registerUndoWithTarget: self selector: @selector(bringBack:) object: @"discarded"];
    expect([self revertToContentsOfURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text" error: NULL],
        @"in undo: reverted");
}
- (NSData *)dataOfType:(NSString *)type error:(NSError **)error
{
    return [text dataUsingEncoding: NSUTF8StringEncoding];
}
- (BOOL)presentError:(NSError *)error
{
    told++;
    shown = [[error localizedDescription] copy];
    shownCode = [error code];
    return NO;
}
@end

@interface RVDataReader : RVDocument
@end

@implementation RVDataReader
- (BOOL)readFromData:(NSData *)data ofType:(NSString *)type error:(NSError **)error
{
    if (fails)
        return NO;
    text = [[NSString alloc] initWithData: data encoding: NSUTF8StringEncoding];
    return YES;
}
@end

@interface RVURLReader : RVDocument
@end

@implementation RVURLReader
- (BOOL)readFromURL:(NSURL *)url ofType:(NSString *)type error:(NSError **)error
{
    text = [[NSString alloc] initWithContentsOfURL: url encoding: NSUTF8StringEncoding error: error];
    return text != nil;
}
@end

// An override of the old method that goes on to the default one.
@interface RVOldReverter : RVDataReader
@end

@implementation RVOldReverter
- (BOOL)revertToSavedFromFile:(NSString *)path ofType:(NSString *)type
{
    oldCalls++;
    return [super revertToSavedFromFile: path ofType: type];
}
@end

// Both revert methods: the documented one is the one used.
@interface RVBothReverter : RVOldReverter
@end

@implementation RVBothReverter
- (BOOL)revertToContentsOfURL:(NSURL *)url ofType:(NSString *)type error:(NSError **)error
{
    newCalls++;
    return [super revertToContentsOfURL: url ofType: type error: error];
}
@end

// An old override that reads by itself, without super.
@interface RVOwnReverter : RVDataReader
@end

@implementation RVOwnReverter
- (BOOL)revertToSavedFromFile:(NSString *)path ofType:(NSString *)type
{
    oldCalls++;
    text = [[NSString alloc] initWithContentsOfFile: path encoding: NSUTF8StringEncoding error: NULL];
    [self updateChangeCount: NSChangeCleared];
    return text != nil;
}
@end

@interface RVFileReader : RVDocument
@end

@implementation RVFileReader
- (BOOL)readFromFile:(NSString *)path ofType:(NSString *)type
{
    readCalls++;
    text = [[NSString alloc] initWithContentsOfFile: path encoding: NSUTF8StringEncoding error: NULL];
    return text != nil;
}
@end

@interface RVRepresentationReader : RVDocument
@end

@implementation RVRepresentationReader
- (BOOL)loadDataRepresentation:(NSData *)data ofType:(NSString *)type
{
    readCalls++;
    text = [[NSString alloc] initWithData: data encoding: NSUTF8StringEncoding];
    return YES;
}
@end

@interface RVCanceller : RVDocument
@end

@implementation RVCanceller
- (BOOL)readFromData:(NSData *)data ofType:(NSString *)type error:(NSError **)error
{
    readCalls++;
    *error = [NSError errorWithDomain: NSCocoaErrorDomain code: NSUserCancelledError userInfo: nil];
    return NO;
}
@end

@interface RVPackageReader : RVDocument
@end

@implementation RVPackageReader
- (BOOL)readFromFileWrapper:(NSFileWrapper *)wrapper ofType:(NSString *)type error:(NSError **)error
{
    text = [[NSString alloc] initWithData: [[[wrapper fileWrappers] objectForKey: @"text"] regularFileContents]
        encoding: NSUTF8StringEncoding];
    return YES;
}
@end

// A regular file that could not be read.
@interface RVUnreadable : NSFileWrapper
@end

@implementation RVUnreadable
// NSFileWrapper's own +alloc can hand out a shared instance of that class, as NSFileWrapperFile's does not.
+ (id)alloc { return NSAllocateObject(self, 0, NULL); }
- (BOOL)isRegularFile { return YES; }
- (BOOL)isDirectory { return NO; }
- (NSData *)regularFileContents { return nil; }
@end

// An application's own -undoManager, which -setUndoManager: knows nothing of.
@interface RVOverrider : RVDataReader {
@public
    NSUndoManager *mine;
    NSUndoManager *other;
}
- (void)revertTwice:(NSString *)path;
@end

@implementation RVOverrider
- (NSUndoManager *)undoManager { return mine; }
// Reverts, and reverts again from inside an undo of a second manager.
- (void)revertTwice:(NSString *)path
{
    NSUndoManager *first = mine;
    [self revertFrom: path];
    mine = other;
    [mine registerUndoWithTarget: self selector: @selector(revertFrom:) object: path];
    [mine undo];
    mine = first;
}
@end

// Reverts inside an undo action and then replaces its undo manager.
@interface RVReplacer : RVDataReader {
@public
    NSUndoManager *next;
}
@end

@implementation RVReplacer
- (void)revertFrom:(NSString *)path
{
    [super revertFrom: path];
    [self setUndoManager: next];
}
@end

// An observer of the application's that raises when a group closes.
@interface RVRaiser : NSObject
- (void)closing:(NSNotification *)note;
@end

@implementation RVRaiser
- (void)closing:(NSNotification *)note { [NSException raise: @"RVException" format: @"the test's observer raises"]; }
@end

// A manager whose groups stay open. After 50 tries it closes them, so that a loop that does not give up still ends.
@interface RVStuckManager : NSUndoManager {
@public
    int ends;
}
@end

@implementation RVStuckManager
- (void)endUndoGrouping
{
    if (++ends > 50)
        [super endUndoGrouping];
}
@end

static void revert(RVDocument *document, NSString *name)
{
    @try {
        [document performSelector: @selector(revertDocumentToSaved:) withObject: nil];
    } @catch (NSException *exception) {
        expect(NO, [name stringByAppendingString: @": no exception"]);
    }
}

// A document saved at path, then changed here and on disk.
static RVDocument *changed(Class kind, NSString *path)
{
    RVDocument *document = [[[kind alloc] init] autorelease];
    document->text = @"first";
    expect([document saveToURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text"
        forSaveOperation: NSSaveOperation error: NULL], @"first save");
    [@"saved" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
    document->text = @"typed";
    [[document undoManager] registerUndoWithTarget: document selector: @selector(bringBack:) object: @"discarded"];
    [document updateChangeCount: NSChangeDone];
    return document;
}

// After the file was read again there is nothing left to undo: an old action would change the fresh contents, and an
// autosave would write that into the file.
static void expectNothingToUndo(RVDocument *document, NSUndoManager *manager, NSString *name)
{
    expect(![manager canUndo] && ![manager canRedo] && [manager groupingLevel] == 0,
        [name stringByAppendingString: @": nothing to undo"]);
    if ([manager canUndo])
        [manager undo];
    expect([document->text isEqualToString: @"saved"] && ![document isDocumentEdited],
        [name stringByAppendingString: @": the fresh contents stay"]);
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    Class panel = NSClassFromString(@"NSAlertPanel");
    SEL make = NSSelectorFromString(@"initWithTitle:message:defaultButton:alternateButton:otherButton:sheet:");
    if (![panel instancesRespondToSelector: make]
        || !class_addMethod(object_getClass(panel), @selector(alloc), (IMP) standInAlloc, "@@:")) {
        printf("FAIL: no stand-in for the alert panel\n");
        return 1;
    }
    NSApp = (id) [[RVPanel alloc] init];

    char name[1024];
    // NSTemporaryDirectory() ends in a slash.
    snprintf(name, sizeof(name), "%s",
        [[NSTemporaryDirectory() stringByAppendingPathComponent: @"revert.XXXXXX"] fileSystemRepresentation]);
    if (mkdtemp(name) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    NSString *folder = [NSString stringWithUTF8String: name];
    NSString *path = [folder stringByAppendingPathComponent: @"doc.txt"];
    RVDocument *document = nil;
    NSUndoManager *manager = nil;

    struct { NSString *name; Class kind; int oldCalls; } cases[] = {
        { @"data reader", [RVDataReader class], 0 }, { @"URL reader", [RVURLReader class], 0 },
        { @"old override", [RVOldReverter class], 1 }, { @"both overridden", [RVBothReverter class], 0 },
        { @"own old override", [RVOwnReverter class], 1 }, { @"file reader", [RVFileReader class], 0 },
        { @"representation reader", [RVRepresentationReader class], 0 },
    };
    answer = NSAlertDefaultReturn;
    for (int i = 0; i < (int) (sizeof(cases) / sizeof(cases[0])); i++) {
        begin(cases[i].name);
        @try {
            document = changed(cases[i].kind, path);
            [[NSFileManager defaultManager] changeFileAttributes:
                [NSDictionary dictionaryWithObject: [NSDate dateWithTimeIntervalSince1970: 1000000] forKey: NSFileModificationDate]
                atPath: path];
            revert(document, cases[i].name);
            expect([document->text isEqualToString: @"saved"] && ![document isDocumentEdited] && document->told == 0,
                [cases[i].name stringByAppendingString: @": reverted"]);
            expect(document->oldCalls == cases[i].oldCalls, [cases[i].name stringByAppendingString: @": the old method"]);
            if (cases[i].kind == [RVBothReverter class])
                expect(document->newCalls == 1, @"both overridden: the documented method");
            if (cases[i].kind == [RVFileReader class] || cases[i].kind == [RVRepresentationReader class])
                expect(document->readCalls == 1, [cases[i].name stringByAppendingString: @": read once"]);
            expect([[document fileModificationDate] timeIntervalSince1970] == 1000000,
                [cases[i].name stringByAppendingString: @": the file's date"]);
            expectNothingToUndo(document, [document undoManager], cases[i].name);
        } @catch (id exception) {
            threw(exception);
        }
    }

    begin(@"an undo manager of the application's own");
    @try {
        RVDocument *owner = [[[RVDataReader alloc] init] autorelease];
        NSUndoManager *own = [[[NSUndoManager alloc] init] autorelease];
        [own setGroupsByEvent: NO];
        [owner setUndoManager: own];
        owner->text = @"first";
        expect([owner saveToURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text"
            forSaveOperation: NSSaveOperation error: NULL], @"own manager: first save");
        [@"saved" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        owner->text = @"typed";
        // One action on the stack, one in groups still open.
        for (int i = 0; i < 3; i++) {
            [own beginUndoGrouping];
            [own registerUndoWithTarget: owner selector: @selector(bringBack:) object: @"discarded"];
            if (i == 0)
                [own endUndoGrouping];
        }
        expect([owner revertToContentsOfURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text" error: NULL],
            @"own manager: reverted");
        expect([owner undoManager] == own, @"own manager: kept");
        expectNothingToUndo(owner, own, @"own manager");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"a read that fails");
    @try {
        document = changed([RVDataReader class], path);
        document->fails = YES;
        revert(document, @"failing read");
        expect(document->told == 1 && [document isDocumentEdited] && [document->text isEqualToString: @"typed"],
            @"failing read: presented, document kept");
        expect([[document undoManager] canUndo], @"failing read: the undo actions kept");
        expect([document->shown isEqualToString: @"The document could not be reverted."], @"failing read: the text");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"an empty file");
    @try {
        document = changed([RVDataReader class], path);
        [[NSData data] writeToFile: path atomically: NO];
        revert(document, @"empty file");
        expect(document->told == 0 && [document->text isEqualToString: @""] && ![document isDocumentEdited],
            @"empty file: reverted to empty text");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"contents that cannot be read");
    @try {
        document = changed([RVDataReader class], path);
        NSError *error = nil;
        BOOL read = [document readFromFileWrapper: [[[RVUnreadable alloc] init] autorelease] ofType: @"public.plain-text"
            error: &error];
        expect(!read && [document->text isEqualToString: @"typed"]
            && [[error localizedDescription] isEqualToString: @"The file could not be read."],
            @"nil contents: an error, document kept");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"a missing file");
    @try {
        document = changed([RVDataReader class], path);
        [[NSFileManager defaultManager] removeItemAtPath: path error: NULL];
        revert(document, @"missing file");
        expect(document->told == 1 && document->shownCode == NSFileReadNoSuchFileError && [document isDocumentEdited]
            && [document->text isEqualToString: @"typed"], @"missing file: presented, document kept");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"a cancelled read");
    @try {
        document = changed([RVCanceller class], path);
        revert(document, @"cancelled read");
        expect(document->readCalls == 1 && document->told == 0 && [document isDocumentEdited],
            @"cancelled read: nothing presented");
        expect([[document undoManager] canUndo], @"cancelled read: the undo actions kept");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"untitled");
    @try {
        document = [[[RVDataReader alloc] init] autorelease];
        document->text = @"typed";
        [document updateChangeCount: NSChangeDone];
        revert(document, @"untitled");
        BOOL reverted = YES;
        @try {
            reverted = [document revertToSavedFromFile: nil ofType: @"public.plain-text"];
        } @catch (NSException *exception) {
            expect(NO, @"nil path: no exception");
        }
        expect(!reverted && document->told == 0 && [document isDocumentEdited] && [document->text isEqualToString: @"typed"],
            @"untitled: nothing happens");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"a package");
    @try {
        NSString *package = [folder stringByAppendingPathComponent: @"doc.rtfd"];
        NSString *inside = [package stringByAppendingPathComponent: @"text"];
        [[NSFileManager defaultManager] createDirectoryAtPath: package withIntermediateDirectories: NO attributes: nil
            error: NULL];
        [@"saved" writeToFile: inside atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        document = [[[RVPackageReader alloc] init] autorelease];
        [document setFileURL: [NSURL fileURLWithPath: package]];
        [document setFileType: @"com.apple.rtfd"];
        document->text = @"typed";
        [document updateChangeCount: NSChangeDone];
        revert(document, @"package");
        expect(document->told == 0 && [document->text isEqualToString: @"saved"] && ![document isDocumentEdited],
            @"package: reverted");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"reverted from inside an undo action");
    @try {
        RVDocument *undoing = changed([RVDataReader class], path);
        manager = [undoing undoManager];
        // Darling's -removeAllActions keeps open groups, so they are closed first.
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        [manager removeAllActions];
        [manager registerUndoWithTarget: undoing selector: @selector(revertFrom:) object: path];
        @try {
            [manager undo];
        } @catch (NSException *exception) {
            expect(NO, @"in undo: no exception");
        }
        expect(![manager isUndoing], @"in undo: the undo finished");
        expectNothingToUndo(undoing, manager, @"in undo");
        [manager registerUndoWithTarget: undoing selector: @selector(bringBack:) object: @"saved"];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        expect([undoing isDocumentEdited], @"in undo: a later edit counts");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"reverted from inside a redo action");
    @try {
        RVDocument *redoing = changed([RVDataReader class], path);
        manager = [redoing undoManager];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        [manager removeAllActions];
        [manager registerUndoWithTarget: redoing selector: @selector(planRevert:) object: path];
        @try {
            [manager undo];
            [manager redo];
        } @catch (NSException *exception) {
            expect(NO, @"in redo: no exception");
        }
        expect(![manager isRedoing], @"in redo: the redo finished");
        expectNothingToUndo(redoing, manager, @"in redo");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"reverted after an undo that raised");
    @try {
        RVDocument *unfinished = changed([RVDataReader class], path);
        manager = [unfinished undoManager];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        [manager removeAllActions];
        [manager registerUndoWithTarget: unfinished selector: @selector(failUndo:) object: nil];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        BOOL undoRaised = NO;
        @try {
            [manager undo];
        } @catch (NSException *exception) {
            undoRaised = YES;
        }
        expect(undoRaised, @"unfinished undo: the exception reaches the caller");
        expect([unfinished revertToContentsOfURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text" error: NULL],
            @"unfinished undo: reverted");
        // -removeAllActions ends the unfinished undo on macOS and with darling-foundation#617. Without that change the
        // manager stays undoing after it, and there is no next undo to check.
        if ([manager isUndoing]) {
            printf("skipped: without darling-foundation#617 the manager is still undoing\n");
        } else {
            [unfinished updateChangeCount: NSChangeCleared];
            [manager registerUndoWithTarget: unfinished selector: @selector(swapText:) object: @"earlier"];
            while ([manager groupingLevel] > 0)
                [manager endUndoGrouping];
            expect([unfinished isDocumentEdited], @"unfinished undo: a later edit counts");
            [manager undo];
            expect(![unfinished isDocumentEdited] && [manager canRedo], @"unfinished undo: a later undo counts");
        }
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"an overridden -undoManager, reverted in two managers");
    @try {
        RVOverrider *overrider = [[[RVOverrider alloc] init] autorelease];
        overrider->mine = [[[NSUndoManager alloc] init] autorelease];
        overrider->other = [[[NSUndoManager alloc] init] autorelease];
        overrider->text = @"first";
        expect([overrider saveToURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text"
            forSaveOperation: NSSaveOperation error: NULL], @"overridden: first save");
        [@"saved" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        manager = overrider->mine;
        [manager registerUndoWithTarget: overrider selector: @selector(revertTwice:) object: path];
        @try {
            [manager undo];
        } @catch (NSException *exception) {
            expect(NO, @"overridden: no exception");
        }
        expect([overrider->text isEqualToString: @"saved"] && ![overrider isDocumentEdited],
            @"overridden: the fresh contents stay, unedited");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"a manager replaced during the undo");
    @try {
        RVReplacer *replacer = (RVReplacer *) changed([RVReplacer class], path);
        manager = [[[replacer undoManager] retain] autorelease];
        replacer->next = [[[NSUndoManager alloc] init] autorelease];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        [manager removeAllActions];
        [manager registerUndoWithTarget: replacer selector: @selector(revertFrom:) object: path];
        [manager undo];
        // The first manager comes back: its next undo counts as any other.
        [replacer setUndoManager: manager];
        [manager removeAllActions];
        [manager registerUndoWithTarget: replacer selector: @selector(bringBack:) object: @"earlier"];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        [replacer updateChangeCount: NSChangeCleared];
        [manager undo];
        expect([replacer isDocumentEdited], @"replaced: a later undo counts");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"an observer that raises");
    @try {
        RVDocument *observed = changed([RVDataReader class], path);
        manager = [observed undoManager];
        RVRaiser *raiser = [[[RVRaiser alloc] init] autorelease];
        [[NSNotificationCenter defaultCenter] addObserver: raiser selector: @selector(closing:)
            name: NSUndoManagerWillCloseUndoGroupNotification object: manager];
        BOOL raised = NO;
        @try {
            [observed revertToContentsOfURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text" error: NULL];
        } @catch (NSException *exception) {
            raised = YES;
        }
        expect(raised, @"raising observer: the exception reaches the caller");
        [[NSNotificationCenter defaultCenter] removeObserver: raiser];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        [observed updateChangeCount: NSChangeCleared];
        [manager registerUndoWithTarget: observed selector: @selector(bringBack:) object: @"saved"];
        while ([manager groupingLevel] > 0)
            [manager endUndoGrouping];
        expect([observed isDocumentEdited], @"raising observer: a later edit counts");
    } @catch (id exception) {
        threw(exception);
    }

    begin(@"a group that stays open");
    @try {
        RVDocument *stuck = changed([RVDataReader class], path);
        RVStuckManager *stays = [[[RVStuckManager alloc] init] autorelease];
        [stuck setUndoManager: stays];
        [stays beginUndoGrouping];
        NSInteger level = [stays groupingLevel];
        expect([stuck revertToContentsOfURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text" error: NULL],
            @"open group: reverted");
        expect(stays->ends <= level, @"open group: no more tries than groups");
    } @catch (id exception) {
        threw(exception);
    }

    // A reader that takes data follows a link, as on macOS (hosted run 53105258827).
    struct { NSString *name; Class kind; } linked[] = {
        { @"data reader at a link", [RVDataReader class] },
        { @"representation reader at a link", [RVRepresentationReader class] },
    };
    NSString *link = [folder stringByAppendingPathComponent: @"link.txt"];
    symlink([path fileSystemRepresentation], [link fileSystemRepresentation]);
    for (int i = 0; i < 2; i++) {
        begin(linked[i].name);
        @try {
            [@"saved" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
            document = [[[linked[i].kind alloc] init] autorelease];
            [document setFileURL: [NSURL fileURLWithPath: link]];
            [document setFileType: @"public.plain-text"];
            document->text = @"typed";
            [document updateChangeCount: NSChangeDone];
            revert(document, linked[i].name);
            expect(document->told == 0 && [document->text isEqualToString: @"saved"] && ![document isDocumentEdited],
                [linked[i].name stringByAppendingString: @": reverted"]);
        } @catch (id exception) {
            threw(exception);
        }
    }

    begin(@"Cancel");
    @try {
        answer = NSAlertAlternateReturn;
        document = changed([RVDataReader class], path);
        revert(document, @"cancel");
        expect(document->told == 0 && [document isDocumentEdited] && [document->text isEqualToString: @"typed"],
            @"cancel: nothing read");
        expect([[document undoManager] canUndo], @"cancel: the undo actions kept");
    } @catch (id exception) {
        threw(exception);
    }

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
