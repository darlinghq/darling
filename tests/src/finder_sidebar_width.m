// CFLAGS: -framework Foundation -framework AppKit -framework ImageIO -framework CoreServices -fobjc-arc -Isrc/Finder src/Finder/FinderDirectory.m src/Finder/FinderDSStore.m src/Finder/FinderFolderStyle.m src/Finder/FinderFreeformLayout.m src/Finder/FinderDrop.m src/Finder/FinderIconViewController.m src/Finder/FinderListViewController.m src/Finder/FinderTypeSelect.m src/Finder/FinderSidebarController.m src/Finder/FinderWindowController.m src/Finder/FinderInfoPanelController.m src/Finder/FinderFileOperation.m src/Finder/FinderItemActions.m src/Finder/FinderOperationQueue.m src/Finder/FinderContextMenu.m src/Finder/FinderInfoResourceDecoder.c src/Finder/FinderPathBar.m src/Finder/FinderPathname.m
// ARGS: "$(mktemp -d)/s"
// Copyright (C) 2026 Lubos Dolezel
//
// The width of the sidebar of a Finder window (src/Finder/FinderWindowController), in process: its divider cannot be
// dragged, a window of another size changes the items' width and leaves the sidebar's alone, and hiding and showing the
// sidebar still works. See tests/finder.md. Needs a display. Usage: finder_sidebar_width <new directory>.
// Prints PASS/FAIL lines; exits 1 on a failure.
#import <AppKit/AppKit.h>
#import "FinderWindowController.h"
#include <stdio.h>

@interface FinderWindowController (Sidebar)
- (BOOL)sidebarShown;
@end

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static NSSplitView *splitViewIn(NSView *view)
{
    if ([view isKindOfClass:[NSSplitView class]])
        return (NSSplitView *) view;
    for (NSView *subview in [view subviews]) {
        NSSplitView *found = splitViewIn(subview);
        if (found != nil)
            return found;
    }
    return nil;
}

static void spin(void)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.2]];
}

static int eventNumber = 1;

static NSEvent *mouse(NSWindow *window, NSEventType type, NSPoint location, NSTimeInterval time)
{
    return [NSEvent mouseEventWithType:type
                              location:location
                         modifierFlags:0
                             timestamp:time
                          windowNumber:[window windowNumber]
                               context:nil
                           eventNumber:eventNumber++
                            clickCount:1
                              pressure:1];
}

// Presses on the divider (a point of the split view), moves 100 points to the right and releases
static void dragDivider(NSWindow *window, NSSplitView *split, CGFloat x)
{
    NSPoint a = [split convertPoint:NSMakePoint(x, 100) toView:nil];
    NSPoint b = [split convertPoint:NSMakePoint(x + 100, 100) toView:nil];
    NSTimeInterval time = [NSDate timeIntervalSinceReferenceDate];
    NSEvent *down = mouse(window, NSEventTypeLeftMouseDown, a, time);

    for (int i = 1; i <= 8; i++)
        [NSApp postEvent:mouse(window, NSEventTypeLeftMouseDragged,
                               NSMakePoint(a.x + (b.x - a.x) * i / 8, a.y + (b.y - a.y) * i / 8), time + 0.01 * i)
                 atStart:NO];
    [NSApp postEvent:mouse(window, NSEventTypeLeftMouseUp, b, time + 0.2) atStart:NO];
    [NSApp sendEvent:down];
    while ([NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate distantPast] inMode:NSDefaultRunLoopMode
                                dequeue:YES] != nil)
        ;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 2) {
            fprintf(stderr, "usage: %s <new directory>\n", argv[0]);
            return 2;
        }
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];
        NSString *folder = [[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Folder"];
        [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:NULL];

        FinderWindowController *controller = [[FinderWindowController alloc] initWithFolderURL:[NSURL fileURLWithPath:folder]];
        [controller showWindow:nil];
        spin();
        NSWindow *window = controller.window;
        NSSplitView *split = splitViewIn([window contentView]);
        expect(split != nil && [[split subviews] count] == 2, @"the window has a split view of the sidebar and the items");
        if (split == nil)
            return 1;
        NSView *sidebar = [[split subviews] objectAtIndex:0];
        NSView *items = [[split subviews] objectAtIndex:1];
        CGFloat width = NSWidth([sidebar frame]);

        // The divider cannot be dragged: not on the divider itself, and not within the points beside it
        for (int offset = 0; offset >= -2; offset--) {
            dragDivider(window, split, NSMaxX([sidebar frame]) + 0.5 + offset);
            spin();
            expect(NSWidth([sidebar frame]) == width,
                   [NSString stringWithFormat:@"a drag from %d points beside the divider leaves the sidebar's width (%g, was %g)",
                                              offset, NSWidth([sidebar frame]), width]);
        }

        // The window changes the items only
        NSRect frame = [window frame];
        CGFloat itemsWidth = NSWidth([items frame]);
        frame.size.width += 150;
        [window setFrame:frame display:YES];
        spin();
        expect(NSWidth([sidebar frame]) == width,
               [NSString stringWithFormat:@"a wider window leaves the sidebar's width (%g, was %g)", NSWidth([sidebar frame]), width]);
        expect(NSWidth([items frame]) == itemsWidth + 150,
               [NSString stringWithFormat:@"a wider window gives the items the width (%g, was %g)", NSWidth([items frame]), itemsWidth]);
        frame.size.width -= 250;
        [window setFrame:frame display:YES];
        spin();
        expect(NSWidth([sidebar frame]) == width,
               [NSString stringWithFormat:@"a narrower window leaves the sidebar's width (%g, was %g)", NSWidth([sidebar frame]), width]);
        expect(NSMaxX([items frame]) == NSWidth([split bounds]), @"the items reach the right edge of the window");

        // Hiding the sidebar gives the items the whole window, showing it brings it back at its width
        [controller toggleSidebar:nil];
        spin();
        expect(![controller sidebarShown], @"the sidebar is hidden");
        expect(NSMaxX([items frame]) == NSWidth([split bounds]) && NSWidth([items frame]) >= NSWidth([split bounds]) - [split dividerThickness],
               [NSString stringWithFormat:@"the items take the whole window without the sidebar (%g of %g)", NSWidth([items frame]),
                                          NSWidth([split bounds])]);
        frame.size.width += 90;
        [window setFrame:frame display:YES];
        spin();
        expect(NSMaxX([items frame]) == NSWidth([split bounds]) && NSWidth([items frame]) >= NSWidth([split bounds]) - [split dividerThickness],
               @"the items still take the whole window when it is resized without the sidebar");
        [controller toggleSidebar:nil];
        spin();
        expect([controller sidebarShown] && NSWidth([sidebar frame]) == 200,
               [NSString stringWithFormat:@"the sidebar is shown again at 200 points (%g)", NSWidth([sidebar frame])]);
        [window close];
    }
    return failures != 0;
}
