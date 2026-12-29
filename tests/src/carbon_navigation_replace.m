// Copyright (C) 2026 Lubos Dolezel
//
// Navigation Services: saving under the name of an existing file. The dialog asks whether to replace it, unless
// it was made with kNavDontConfirmReplacement; the reply says that a file is replaced. The program saves into a
// folder it creates in /tmp and answers the dialog itself.
//
// Needs a window system (X11 or Wayland); 32-bit only (the program is built as the applications that use
// Navigation Services are).
//
// Build: clang -arch i386 carbon_navigation_replace.m -framework Carbon -framework AppKit -framework Foundation
#import <AppKit/AppKit.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#ifdef __LP64__
int main(void) {
    printf("PASS carbon_navigation_replace (no 64-bit API)\n");
    return 0;
}
#else

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static void after(NSTimeInterval delay, void (^block)(void)) {
    NSTimer *timer = [NSTimer timerWithTimeInterval: delay repeats: NO block: ^(NSTimer *t) { block(); }];
    [[NSRunLoop currentRunLoop] addTimer: timer forMode: NSModalPanelRunLoopMode];
}

static NSButton *buttonTitled(NSView *view, NSString *title) {
    if ([view isKindOfClass: [NSButton class]] && [[(NSButton *) view title] isEqual: title])
        return (NSButton *) view;
    for (NSView *subview in [view subviews]) {
        NSButton *button = buttonTitled(subview, title);
        if (button)
            return button;
    }
    return nil;
}

static void press(NSWindow *panel, NSString *title) {
    NSButton *button = buttonTitled([[panel attachedSheet] contentView], title);
    CHECK(button != nil);
    [button performClick: nil];
}

static AEDesc folder;

static void run(NavDialogOptionFlags flags) {
    NavDialogOptions options;
    NavReplyRecord reply;
    __block NSWindow *panel = nil;
    __block BOOL asked = NO, keptAfterCancel = NO;

    NavGetDefaultDialogOptions(&options);
    CFStringGetPascalString(CFSTR("existing.txt"), options.savedFileName, sizeof(options.savedFileName),
        kCFStringEncodingMacRoman);
    options.dialogOptionFlags |= flags;

    after(1, ^{
        panel = [NSApp modalWindow];
        [panel performSelector: @selector(ok:) withObject: nil];
    });
    if ((flags & kNavDontConfirmReplacement) == 0) {
        after(2, ^{
            asked = [panel attachedSheet] != nil;
            press(panel, @"Cancel");
        });
        after(3, ^{
            keptAfterCancel = [panel isVisible] && [panel attachedSheet] == nil;
            [panel performSelector: @selector(ok:) withObject: nil];
        });
        after(4, ^{ press(panel, @"Replace"); });
    }
    // never leaves the dialog up
    after(8, ^{ [panel performSelector: @selector(cancel:) withObject: nil]; });

    CHECK(NavPutFile(&folder, &reply, &options, NULL, 'TEXT', 'ttxt', NULL) == noErr);
    BOOL confirms = (flags & kNavDontConfirmReplacement) == 0;
    CHECK(asked == confirms);
    CHECK(keptAfterCancel == confirms);
    CHECK(reply.validRecord && reply.replacing);
    NavDisposeReply(&reply);
}

int main(void) {
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        alarm(60);
        char dir[] = "/tmp/nav-replace.XXXXXX", file[1024];
        if (!mkdtemp(dir))
            return 2;
        snprintf(file, sizeof(file), "%s/existing.txt", dir);
        fclose(fopen(file, "w"));

        [NSApplication sharedApplication];
        FSRef ref;
        if (FSPathMakeRef((const UInt8 *) dir, &ref, NULL) != noErr
            || AECreateDesc(typeFSRef, &ref, sizeof(ref), &folder) != noErr)
            return 2;
        run(kNavDontConfirmReplacement);
        run(0);

        unlink(file);
        rmdir(dir);
        if (failures)
            printf("FAIL carbon_navigation_replace: %d check(s)\n", failures);
        else
            printf("PASS carbon_navigation_replace\n");
        return failures != 0;
    }
}
#endif
