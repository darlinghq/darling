// CFLAGS: -framework Cocoa
// Copyright (C) 2026 Lubos Dolezel
//
// Closing the window of an edited document. The same checks pass unchanged on macOS 10.14.4 and 26.7.3:
//   - typing in a text view whose undo manager is the document's counts as a change: the document is edited (and,
//     for a class that does not autosave in place, its window shows it);
//   - closing the window then asks what to do with the changes in a sheet of the window, which stays open until
//     the question is answered; Cancel keeps window and changes, discarding closes both (the sheet's buttons can
//     only be read where it is not a remote view, i.e. on 10.14);
//   - a document that autosaves in place and has its file is saved there and closes without a question;
//   - a plain window with a text view has no document and closes without a question.
// Usage: appkit_document_close_unsaved [<mode> [<output file>]], mode: all (the default), plain, autosave,
// autosave-file or window. Prints PASS/FAIL lines (and what it observed); exits 1 on a failure. Needs a display
// (X11 with a window manager, or Wayland), and no other application's window up that asks questions.
#import <Cocoa/Cocoa.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
static BOOL gAutosave;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static void spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: seconds]];
}

// Instance variables and accessors written out: the 32-bit runtime has no property synthesis
@interface DCDocument : NSDocument {
    NSTextView *textView;
}
- (NSTextView *)textView;
@end

@implementation DCDocument
- (NSTextView *)textView { return textView; }
+ (BOOL)autosavesInPlace { return gAutosave; }
- (NSString *)windowNibName { return nil; }
- (void)makeWindowControllers
{
    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(200, 200, 480, 320)
        styleMask: NSTitledWindowMask | NSClosableWindowMask | NSResizableWindowMask
        backing: NSBackingStoreBuffered defer: NO];
    NSScrollView *scroll = [[NSScrollView alloc] initWithFrame: [[window contentView] bounds]];
    [scroll setHasVerticalScroller: YES];
    [scroll setAutoresizingMask: NSViewWidthSizable | NSViewHeightSizable];
    NSTextView *text = [[NSTextView alloc] initWithFrame: [scroll bounds]];
    [text setAllowsUndo: YES];
    [text setAutoresizingMask: NSViewWidthSizable];
    [scroll setDocumentView: text];
    [[window contentView] addSubview: scroll];
    textView = text;
    NSWindowController *controller = [[NSWindowController alloc] initWithWindow: window];
    [self addWindowController: controller];
}
- (NSData *)dataOfType:(NSString *)type error:(NSError **)error
{
    return [[textView string] dataUsingEncoding: NSUTF8StringEncoding];
}
- (BOOL)readFromData:(NSData *)data ofType:(NSString *)type error:(NSError **)error { return YES; }
@end

static void collectDepth(NSView *view, NSMutableArray *lines, int depth)
{
    NSString *title = @"";
    if ([view isKindOfClass: [NSButton class]])
        title = [NSString stringWithFormat: @" title=%@", [(NSButton *) view title]];
    else if ([view isKindOfClass: [NSTextField class]])
        title = [NSString stringWithFormat: @" value=%@", [(NSTextField *) view stringValue]];
    [lines addObject: [NSString stringWithFormat: @"%*s%@%@", depth * 2, "", NSStringFromClass([view class]), title]];
    for (NSView *sub in [view subviews])
        collectDepth(sub, lines, depth + 1);
}

static void collect(NSView *view, NSMutableArray *lines)
{
    collectDepth(view, lines, 0);
}

static NSButton *buttonTitled(NSView *view, NSString *prefix)
{
    if ([view isKindOfClass: [NSButton class]] && [[(NSButton *) view title] hasPrefix: prefix])
        return (NSButton *) view;
    for (NSView *sub in [view subviews]) {
        NSButton *found = buttonTitled(sub, prefix);
        if (found != nil)
            return found;
    }
    return nil;
}

static NSWindow *askingWindow(NSWindow *owner)
{
    if ([owner attachedSheet] != nil)
        return [owner attachedSheet];
    for (NSWindow *w in [NSApp windows])
        if (w != owner && [w isVisible] && ![w isKindOfClass: NSClassFromString(@"NSMenuWindow")] && [[w contentView] isKindOfClass: [NSView class]]) {
            NSMutableArray *lines = [NSMutableArray array];
            collect([w contentView], lines);
            if ([lines count] > 0)
                return w;
        }
    return nil;
}

static void runDocument(BOOL fileBacked)
{
    // No bundle with document types here, so the document is made and shown by hand
    DCDocument *doc = [[DCDocument alloc] init];
    [[NSDocumentController sharedDocumentController] addDocument: doc];
    NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSString stringWithFormat: @"docclose-%d.txt", getpid()]];
    if (fileBacked) {
        [@"" writeToFile: path atomically: YES encoding: NSUTF8StringEncoding error: NULL];
        [doc setFileURL: [NSURL fileURLWithPath: path]];
        [doc setFileType: @"public.plain-text"];
    }
    [doc makeWindowControllers];
    [doc showWindows];
    expect(doc != nil, @"an untitled document opens");
    NSWindow *window = [[[doc windowControllers] firstObject] window];
    [window makeKeyAndOrderFront: nil];
    spin(1);
    printf("autosavesInPlace: %d\n", gAutosave);
    expect(![doc isDocumentEdited], @"a new document is not edited");

    [window makeFirstResponder: [doc textView]];
    [[doc textView] insertText: @"typed text"];
    spin(0.5);
    printf("undo manager canUndo: %d\n", [[doc undoManager] canUndo]);
    expect([doc isDocumentEdited], @"typing marks the document edited");
    printf("window shows edited: %d\n", [window isDocumentEdited]);
    if (!gAutosave)
        expect([window isDocumentEdited], @"the window shows the document as edited");

    [window performClose: nil];
    spin(2);
    if (fileBacked) {
        // A document that autosaves in place with its file is saved there when it closes, without asking
        NSString *saved = [NSString stringWithContentsOfFile: path encoding: NSUTF8StringEncoding error: NULL];
        expect(![window isVisible], @"a document with its file closes");
        expect([window attachedSheet] == nil, @"closing a document with its file that autosaves in place asks nothing");
        expect([saved isEqualToString: @"typed text"], @"its changes are saved in its file");
        [[NSFileManager defaultManager] removeItemAtPath: path error: NULL];
        return;
    }
    NSWindow *ask = askingWindow(window);
    printf("sheet attached: %d, other asking window: %d, window visible: %d\n", [window attachedSheet] != nil, ask != nil && ask != [window attachedSheet], [window isVisible]);
    NSMutableArray *lines = [NSMutableArray array];
    if (ask != nil)
        collect([ask contentView], lines);
    for (NSString *line in lines)
        printf("  %s\n", [line UTF8String]);
    expect(ask != nil, @"closing the edited document asks about its changes");
    expect([window isVisible], @"the window stays while the question is open");

    // Cancel keeps the window
    NSButton *cancel = ask ? buttonTitled([ask contentView], @"Cancel") : nil;
    if (cancel != nil) {
        [cancel performClick: nil];
        spin(1);
        expect([window isVisible], @"Cancel keeps the window open");
        expect([doc isDocumentEdited], @"Cancel keeps the changes");
        [window performClose: nil];
        spin(2);
        ask = askingWindow(window);
    }
    // discard
    NSButton *discard = nil;
    for (NSString *title in @[@"Delete", @"Don", @"Discard", @"No"])
        if (ask != nil && (discard = buttonTitled([ask contentView], title)) != nil)
            break;
    printf("discard button: %s\n", discard ? [[discard title] UTF8String] : "(none)");
    if (discard != nil) {
        [discard performClick: nil];
        spin(2);
        expect(![window isVisible], @"discarding closes the window");
        expect([[[NSDocumentController sharedDocumentController] documents] count] == 0, @"the document is closed");
    }
}

static void runPlainWindow(void)
{
    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(200, 200, 480, 320)
        styleMask: NSTitledWindowMask | NSClosableWindowMask backing: NSBackingStoreBuffered defer: NO];
    NSTextView *text = [[NSTextView alloc] initWithFrame: [[window contentView] bounds]];
    [text setAllowsUndo: YES];
    [[window contentView] addSubview: text];
    [window makeKeyAndOrderFront: nil];
    spin(1);
    [window makeFirstResponder: text];
    [text insertText: @"typed text"];
    spin(0.5);
    [window performClose: nil];
    spin(2);
    expect([window attachedSheet] == nil, @"a plain window with typed text closes without a sheet");
    expect(![window isVisible], @"a plain window with typed text closes");
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        [NSApp activateIgnoringOtherApps: YES];
        spin(0.5);
        if (argc > 2)
            freopen(argv[2], "w", stdout);
        setvbuf(stdout, NULL, _IOLBF, 0);
        const char *mode = argc > 1 ? argv[1] : "all";
        BOOL all = strcmp(mode, "all") == 0;
        if (all || strcmp(mode, "plain") == 0) {
            printf("# a document class that does not autosave in place\n");
            gAutosave = NO;
            runDocument(NO);
        }
        if (all || strcmp(mode, "autosave") == 0) {
            printf("# a document class that autosaves in place, a new document\n");
            gAutosave = YES;
            runDocument(NO);
        }
        if (all || strcmp(mode, "autosave-file") == 0) {
            printf("# a document class that autosaves in place, a document with its file\n");
            gAutosave = YES;
            runDocument(YES);
        }
        if (all || strcmp(mode, "window") == 0) {
            printf("# a plain window\n");
            runPlainWindow();
        }
    }
    return failures != 0;
}
