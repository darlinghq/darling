/*
This file is part of Darling.

Made by Lê Đình Quốc Hưng @bobbyshop-vui

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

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
    NSMutableSet *ancestorIDs;  // enclosing views of a picked view, drawn as a faint outline
    NSMutableSet *classNames;   // when not empty, only views of these classes
    BOOL subclasses;            // classNames also match subclasses
    BOOL outline;
    BOOL labels;
}
@end
@implementation UIDHighlightConfig
// Releases the instance variables; Example (#bybylang): release(self.field)
- (void) dealloc {
    [kinds release];
    [viewIDs release];
    [ancestorIDs release];
    [classNames release];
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

// Whether a view is of the named class; classes this AppKit does not have are never matched; Example (#bybylang): let c = classNamed(name); c != nil and v of c
static BOOL UIDIsKindOfNamed(NSView *view, NSString *name) {
    Class cls = NSClassFromString(name);
    return cls != Nil && [view isKindOfClass: cls];
}

// Kind label of a view for colouring: button, text, label, image, scroll or custom; Example (#bybylang): if v of NSBox: "box" elif v of NSButton: "button" else: "custom"
static NSString *UIDKindOf(NSView *view) {
    if ([view isKindOfClass: [NSPopUpButton class]]) return @"popup";
    if ([view isKindOfClass: [NSSegmentedControl class]]) return @"segmented";
    if (UIDIsKindOfNamed(view, @"NSSlider")) return @"slider";
    if (UIDIsKindOfNamed(view, @"NSStepper")) return @"stepper";
    if (UIDIsKindOfNamed(view, @"NSProgressIndicator")) return @"progress";
    if (UIDIsKindOfNamed(view, @"NSTabView") || UIDIsKindOfNamed(view, @"NSSplitView") || UIDIsKindOfNamed(view, @"NSStackView")) return @"container";
    if (UIDIsKindOfNamed(view, @"NSTableView") || UIDIsKindOfNamed(view, @"NSOutlineView")) return @"table";
    if ([view isKindOfClass: [NSButton class]]) return @"button";
    if ([view isKindOfClass: [NSTextView class]]) return @"text";
    if ([view isKindOfClass: [NSTextField class]]) return [(NSTextField *) view isEditable] ? @"text" : @"label";
    if ([view isKindOfClass: [NSImageView class]]) return @"image";
    if ([view isKindOfClass: [NSScrollView class]]) return @"scroll";
    if ([view isKindOfClass: [NSControl class]]) return @"button";
    if ([view isKindOfClass: [NSBox class]]) return @"box";
    return @"custom";
}

// Colour used for a kind of view; Example (#bybylang): case kind: of "button": blue of "text": green else: yellow
static NSColor *UIDKindColor(NSString *kind) {
    if ([kind isEqualToString: @"button"]) return [NSColor colorWithCalibratedRed: 0.1 green: 0.4 blue: 1.0 alpha: 1.0];
    if ([kind isEqualToString: @"text"]) return [NSColor colorWithCalibratedRed: 0.1 green: 0.7 blue: 0.2 alpha: 1.0];
    if ([kind isEqualToString: @"label"]) return [NSColor colorWithCalibratedRed: 0.5 green: 0.5 blue: 0.5 alpha: 1.0];
    if ([kind isEqualToString: @"image"]) return [NSColor colorWithCalibratedRed: 1.0 green: 0.55 blue: 0.0 alpha: 1.0];
    if ([kind isEqualToString: @"scroll"]) return [NSColor colorWithCalibratedRed: 0.6 green: 0.2 blue: 0.8 alpha: 1.0];
    if ([kind isEqualToString: @"popup"]) return [NSColor colorWithCalibratedRed: 0.0 green: 0.75 blue: 1.0 alpha: 1.0];
    if ([kind isEqualToString: @"segmented"]) return [NSColor colorWithCalibratedRed: 0.35 green: 0.3 blue: 0.9 alpha: 1.0];
    if ([kind isEqualToString: @"slider"]) return [NSColor colorWithCalibratedRed: 0.95 green: 0.3 blue: 0.6 alpha: 1.0];
    if ([kind isEqualToString: @"stepper"]) return [NSColor colorWithCalibratedRed: 0.7 green: 0.45 blue: 0.2 alpha: 1.0];
    if ([kind isEqualToString: @"progress"]) return [NSColor colorWithCalibratedRed: 0.4 green: 0.8 blue: 0.4 alpha: 1.0];
    if ([kind isEqualToString: @"table"]) return [NSColor colorWithCalibratedRed: 0.3 green: 0.3 blue: 0.3 alpha: 1.0];
    if ([kind isEqualToString: @"container"]) return [NSColor colorWithCalibratedRed: 0.2 green: 0.5 blue: 0.5 alpha: 1.0];
    if ([kind isEqualToString: @"box"]) return [NSColor colorWithCalibratedRed: 0.0 green: 0.65 blue: 0.65 alpha: 1.0];
    if ([kind isEqualToString: @"hidden"]) return [NSColor colorWithCalibratedRed: 1.0 green: 0.0 blue: 0.0 alpha: 1.0];
    return [NSColor colorWithCalibratedRed: 0.9 green: 0.8 blue: 0.0 alpha: 1.0];
}

// Reason a view is normally not visible, or nil; Example (#bybylang): if v.hidden: "hidden" elif v.alpha <= 0: "alpha 0" elif v.bounds.empty: "empty"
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
// The overlay lets every click through; Example (#bybylang): return nil
- (NSView *) hitTest: (NSPoint) point {
    return nil;
}
// The overlay is transparent; Example (#bybylang): return false
- (BOOL) isOpaque {
    return NO;
}
// Releases the instance variables; Example (#bybylang): release(self.field)
- (void) dealloc {
    [config release];
    [super dealloc];
}
// Draws the outline, tint and label of each selected view; Example (#bybylang): for v in walk(root): outline(v.rect); label(v)
- (void) drawRect: (NSRect) dirty {
    NSWindow *window = [self window];
    NSView *root = [window contentView];
    if (root == nil || config == nil) return;
    NSDictionary *attributes = @{NSFontAttributeName: [NSFont systemFontOfSize: 8.0], NSForegroundColorAttributeName: [NSColor blackColor]};
    __block int drawn = 0;
    UIDWalkViews(root, ^(NSView *view, NSView *parent, int depth) {
        if (view == self || drawn >= 3000) return;
        BOOL context = NO;
        if (config->viewIDs.count && ![config->viewIDs containsObject: UIDViewID(view)]) {
            context = [config->ancestorIDs containsObject: UIDViewID(view)];
            if (!context) return;
        }
        if (config->classNames.count) {
            BOOL match = NO;
            for (NSString *name in config->classNames) {
                Class cls = NSClassFromString(name);
                if (config->subclasses ? [view isKindOfClass: cls] : [view isMemberOfClass: cls]) { match = YES; break; }
            }
            if (!match) return;
        }
        NSString *reason = UIDInvisibleReason(view);
        NSString *kind = reason ? @"hidden" : UIDKindOf(view);
        if (config->viewIDs.count == 0 && config->classNames.count == 0 && ![config->kinds containsObject: kind]) return;
        NSRect rect = [self convertRect: [view bounds] fromView: view];
        if (rect.size.width < 1 && rect.size.height < 1) {
            rect.size = NSMakeSize(3, 3);
        }
        NSColor *color = UIDKindColor(kind);
        NSBezierPath *path = [NSBezierPath bezierPathWithRect: NSInsetRect(rect, 0.5, 0.5)];
        if (context) color = [color colorWithAlphaComponent: 0.35];
        if (!config->outline && !context) {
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
        if (config->labels && !context) {
            NSRect screen = UIDViewScreenRect(view);
            NSString *label = [NSString stringWithFormat: @"%@%@ %g,%g %gx%g", reason ? [NSString stringWithFormat: @"%@ ", reason] : @"",
                               NSStringFromClass([view class]), screen.origin.x, screen.origin.y, screen.size.width, screen.size.height];
            [label drawAtPoint: NSMakePoint(rect.origin.x + 2, NSMaxY(rect) - 10) withAttributes: attributes];
        }
        drawn++;
    });
}
@end

// Marks every overlay for redraw; Example (#bybylang): for o in overlays: o.setNeedsDisplay(true)
static void UIDRefreshOverlays(void) {
    for (UIDHighlightOverlayView *overlay in [gOverlays allValues]) [overlay setNeedsDisplay: YES];
}

// Removes the overlays of one window or of all windows; returns how many; Example (#bybylang): for o in overlays: if only.isNil or o.window == only: o.removeFromSuperview()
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

// The highlight command: puts overlays on windows, selected by kind, class, view id or screen point; Example (#bybylang): case sub: of "on": addOverlays(kinds) of "off": removeOverlays()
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
        return [NSString stringWithFormat: @"%lu overlay(s) active (kinds: button text label image scroll box popup segmented slider stepper progress table container custom hidden)\n", (unsigned long) [gOverlays count]];
    }
    if (![sub isEqualToString: @"on"] && ![sub isEqualToString: @"view"] && ![sub isEqualToString: @"class"] && ![sub isEqualToString: @"at"]) {
        if (err) *err = @"usage: highlight on [kind ...] [--outline] [--no-labels] [--window=N] | highlight view <viewid> | highlight class <ClassName> [--subclasses] | highlight at <x> <y> | highlight off | highlight status";
        return nil;
    }
    UIDHighlightConfig *config = [[[UIDHighlightConfig alloc] init] autorelease];
    config->kinds = [[NSMutableSet alloc] init];
    config->viewIDs = [[NSMutableSet alloc] init];
    config->ancestorIDs = [[NSMutableSet alloc] init];
    config->classNames = [[NSMutableSet alloc] init];
    config->subclasses = [args->flags containsObject: @"subclasses"];
    config->outline = [args->flags containsObject: @"outline"];
    config->labels = ![args->flags containsObject: @"no-labels"];
    NSArray *allKinds = @[@"button", @"text", @"label", @"image", @"scroll", @"box", @"popup", @"segmented", @"slider", @"stepper", @"progress", @"table", @"container", @"custom", @"hidden"];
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
    } else if ([sub isEqualToString: @"class"]) {
        if ([extra count] != 1 || NSClassFromString([extra objectAtIndex: 0]) == nil) {
            if (err) *err = [extra count] == 1 ? [NSString stringWithFormat: @"unknown class '%@'", [extra objectAtIndex: 0]] : @"usage: highlight class <ClassName> [--subclasses]";
            return nil;
        }
        [config->classNames addObject: [extra objectAtIndex: 0]];
    } else if ([sub isEqualToString: @"at"]) {
        if ([extra count] != 2) {
            if (err) *err = @"usage: highlight at <x> <y> (screen coordinates, as in hit)";
            return nil;
        }
        NSPoint point = NSMakePoint([[extra objectAtIndex: 0] doubleValue], [[extra objectAtIndex: 1] doubleValue]);
        NSView *picked = nil;
        for (NSWindow *window in UIDOrderedWindows()) {
            if (![window isVisible] || [window contentView] == nil) continue;
            NSView *top = [[window contentView] superview] ?: [window contentView];
            picked = [top hitTest: [top convertPoint: UIDScreenToWindow(window, point) fromView: nil]];
            if (picked) { only = window; break; }
        }
        if (picked == nil) {
            if (err) *err = @"no view at that point";
            return nil;
        }
        [config->viewIDs addObject: UIDViewID(picked)];
        for (NSView *v = [picked superview]; v != nil; v = [v superview]) [config->ancestorIDs addObject: UIDViewID(v)];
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
// Timer callback that redraws the overlays; Example (#bybylang): refreshOverlays()
+ (void) refreshOverlays: (NSTimer *) timer {
    UIDRefreshOverlays();
}
@end
