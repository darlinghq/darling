// Made by Lê Đình Quốc Hưng @bobbyshop-vui
// The highlight command: a transparent overlay view on top of each window that outlines and tints the views by kind,
// and marks views that are hidden, transparent, empty or clipped (which are normally invisible), with small coordinate labels.
// The overlay ignores the mouse and is removed by `highlight off`.
#import "uidebug.h"
#import <objc/runtime.h>

// What to show and how, shared by all overlays.
@interface UIDHighlightConfig : NSObject {
@public
    NSMutableSet *kinds;        // button, text, label, image, scroll, custom, hidden
    NSMutableSet *viewIDs;      // when not empty, only these views
    BOOL outline;
    BOOL labels;
}
@end
@implementation UIDHighlightConfig
- (void) dealloc {
    [kinds release];
    [viewIDs release];
    [super dealloc];
}
@end

@interface UIDHighlightOverlayView : NSView {
@public
    UIDHighlightConfig *config;
}
@end

static NSMutableDictionary *gOverlays; // window pointer string -> overlay view
static NSTimer *gTimer;

// Kind label of a view for colouring: button, text, label, image, scroll or custom.
static NSString *UIDKindOf(NSView *view) {
    if ([view isKindOfClass: [NSButton class]] || [view isKindOfClass: [NSSegmentedControl class]]) return @"button";
    if ([view isKindOfClass: [NSTextView class]]) return @"text";
    if ([view isKindOfClass: [NSTextField class]]) return [(NSTextField *) view isEditable] ? @"text" : @"label";
    if ([view isKindOfClass: [NSImageView class]]) return @"image";
    if ([view isKindOfClass: [NSScrollView class]]) return @"scroll";
    if ([view isKindOfClass: [NSControl class]]) return @"button";
    if ([view isKindOfClass: [NSBox class]]) return @"box";
    return @"custom";
}

static NSColor *UIDKindColor(NSString *kind) {
    if ([kind isEqualToString: @"button"]) return [NSColor colorWithCalibratedRed: 0.1 green: 0.4 blue: 1.0 alpha: 1.0];
    if ([kind isEqualToString: @"text"]) return [NSColor colorWithCalibratedRed: 0.1 green: 0.7 blue: 0.2 alpha: 1.0];
    if ([kind isEqualToString: @"label"]) return [NSColor colorWithCalibratedRed: 0.5 green: 0.5 blue: 0.5 alpha: 1.0];
    if ([kind isEqualToString: @"image"]) return [NSColor colorWithCalibratedRed: 1.0 green: 0.55 blue: 0.0 alpha: 1.0];
    if ([kind isEqualToString: @"scroll"]) return [NSColor colorWithCalibratedRed: 0.6 green: 0.2 blue: 0.8 alpha: 1.0];
    if ([kind isEqualToString: @"hidden"]) return [NSColor colorWithCalibratedRed: 1.0 green: 0.0 blue: 0.0 alpha: 1.0];
    return [NSColor colorWithCalibratedRed: 0.9 green: 0.8 blue: 0.0 alpha: 1.0];
}

// Reason a view is normally not visible, or nil.
static NSString *UIDInvisibleReason(NSView *view) {
    if ([view isHidden]) return @"hidden";
    if ([view isHiddenOrHasHiddenAncestor]) return @"ancestor hidden";
    for (NSView *v = view; v != nil; v = [v superview]) {
        if ([v respondsToSelector: @selector(alphaValue)] && [v alphaValue] <= 0.0) return @"alpha 0";
    }
    NSRect b = [view bounds];
    if (b.size.width <= 0 || b.size.height <= 0) return @"empty";
    return nil;
}

@implementation UIDHighlightOverlayView
- (NSView *) hitTest: (NSPoint) point {
    return nil;
}
- (BOOL) isOpaque {
    return NO;
}
- (void) dealloc {
    [config release];
    [super dealloc];
}
- (void) drawRect: (NSRect) dirty {
    NSWindow *window = [self window];
    NSView *root = [window contentView];
    if (root == nil || config == nil) return;
    NSDictionary *attributes = @{NSFontAttributeName: [NSFont systemFontOfSize: 8.0], NSForegroundColorAttributeName: [NSColor blackColor]};
    __block int drawn = 0;
    UIDWalkViews(root, ^(NSView *view, NSView *parent, int depth) {
        if (view == self || drawn >= 3000) return;
        if (config->viewIDs.count && ![config->viewIDs containsObject: UIDViewID(view)]) return;
        NSString *reason = UIDInvisibleReason(view);
        NSString *kind = reason ? @"hidden" : UIDKindOf(view);
        if (config->viewIDs.count == 0 && ![config->kinds containsObject: kind]) return;
        NSRect rect = [self convertRect: [view bounds] fromView: view];
        if (rect.size.width < 1 && rect.size.height < 1) {
            rect.size = NSMakeSize(3, 3);
        }
        NSColor *color = UIDKindColor(kind);
        NSBezierPath *path = [NSBezierPath bezierPathWithRect: NSInsetRect(rect, 0.5, 0.5)];
        if (!config->outline) {
            [[color colorWithAlphaComponent: 0.18] setFill];
            [path fill];
        }
        [color setStroke];
        [path setLineWidth: 1.0];
        if (reason) {
            CGFloat dash[2] = {3, 2};
            [path setLineDash: dash count: 2 phase: 0];
        }
        [path stroke];
        if (config->labels) {
            NSRect screen = UIDViewScreenRect(view);
            NSString *label = [NSString stringWithFormat: @"%@%@ %g,%g %gx%g", reason ? [NSString stringWithFormat: @"%@ ", reason] : @"",
                               NSStringFromClass([view class]), screen.origin.x, screen.origin.y, screen.size.width, screen.size.height];
            [label drawAtPoint: NSMakePoint(rect.origin.x + 2, NSMaxY(rect) - 10) withAttributes: attributes];
        }
        drawn++;
    });
}
@end

static void UIDRefreshOverlays(void) {
    for (UIDHighlightOverlayView *overlay in [gOverlays allValues]) [overlay setNeedsDisplay: YES];
}

static NSUInteger UIDRemoveOverlays(NSWindow *only) {
    NSUInteger removed = 0;
    for (NSString *key in [gOverlays allKeys]) {
        UIDHighlightOverlayView *overlay = [gOverlays objectForKey: key];
        if (only && [overlay window] != only) continue;
        [overlay removeFromSuperview];
        [gOverlays removeObjectForKey: key];
        removed++;
    }
    if ([gOverlays count] == 0) { [gTimer invalidate]; gTimer = nil; }
    return removed;
}

NSString *UIDCmdHighlight(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSArray *p = args->positional;
    NSString *sub = [p count] ? [p objectAtIndex: 0] : @"status";
    if (gOverlays == nil) gOverlays = [[NSMutableDictionary alloc] init];
    NSWindow *only = nil;
    NSString *windowOption = [args->options objectForKey: @"window"];
    if (windowOption) {
        only = UIDWindowArg(windowOption, err);
        if (only == nil) return nil;
    }
    if ([sub isEqualToString: @"off"]) return [NSString stringWithFormat: @"removed %lu overlay(s)\n", (unsigned long) UIDRemoveOverlays(only)];
    if ([sub isEqualToString: @"status"]) {
        return [NSString stringWithFormat: @"%lu overlay(s) active (kinds: button text label image scroll custom hidden)\n", (unsigned long) [gOverlays count]];
    }
    if (![sub isEqualToString: @"on"] && ![sub isEqualToString: @"view"]) {
        if (err) *err = @"usage: highlight on [kind ...] [--outline] [--no-labels] [--window=N] | highlight view <viewid> | highlight off | highlight status";
        return nil;
    }
    UIDHighlightConfig *config = [[[UIDHighlightConfig alloc] init] autorelease];
    config->kinds = [[NSMutableSet alloc] init];
    config->viewIDs = [[NSMutableSet alloc] init];
    config->outline = [args->flags containsObject: @"outline"];
    config->labels = ![args->flags containsObject: @"no-labels"];
    NSArray *allKinds = @[@"button", @"text", @"label", @"image", @"scroll", @"custom", @"hidden"];
    NSArray *extra = [p subarrayWithRange: NSMakeRange(1, [p count] - 1)];
    if ([sub isEqualToString: @"view"]) {
        if ([extra count] != 1) {
            if (err) *err = @"usage: highlight view <viewid>";
            return nil;
        }
        NSView *view = UIDFindViewByID([extra objectAtIndex: 0], err);
        if (view == nil) return nil;
        [config->viewIDs addObject: UIDViewID(view)];
        only = only ?: [view window];
    } else if ([extra count] == 0 || [extra containsObject: @"all"]) {
        [config->kinds addObjectsFromArray: allKinds];
    } else {
        for (NSString *kind in extra) {
            if (![allKinds containsObject: kind]) {
                if (err) *err = [NSString stringWithFormat: @"unknown kind '%@' (choose from: %@, all)", kind, [allKinds componentsJoinedByString: @" "]];
                return nil;
            }
            [config->kinds addObject: kind];
        }
    }
    UIDRemoveOverlays(only);
    NSUInteger added = 0;
    for (NSWindow *window in UIDAllWindows()) {
        if (only && window != only) continue;
        if (![window isVisible] || [window contentView] == nil) continue;
        NSView *host = [[window contentView] superview] ?: [window contentView];
        UIDHighlightOverlayView *overlay = [[[UIDHighlightOverlayView alloc] initWithFrame: [host bounds]] autorelease];
        overlay->config = [config retain];
        [overlay setAutoresizingMask: NSViewWidthSizable | NSViewHeightSizable];
        [host addSubview: overlay positioned: NSWindowAbove relativeTo: nil];
        [overlay setNeedsDisplay: YES];
        [gOverlays setObject: overlay forKey: [NSString stringWithFormat: @"%p", window]];
        added++;
    }
    if (added == 0) {
        if (err) *err = @"no visible window to put an overlay on";
        return nil;
    }
    if (gTimer == nil) {
        gTimer = [NSTimer scheduledTimerWithTimeInterval: 0.5 target: [UIDHighlightOverlayView class] selector: @selector(refreshOverlays:) userInfo: nil repeats: YES];
    }
    return [NSString stringWithFormat: @"overlay on %lu window(s), refreshed twice a second; colours: button blue, text green, label grey, image orange, "
            @"scroll purple, custom yellow, hidden/alpha 0/empty red dashed\n", (unsigned long) added];
}

@implementation UIDHighlightOverlayView (Refresh)
+ (void) refreshOverlays: (NSTimer *) timer {
    UIDRefreshOverlays();
}
@end
