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

// The commands that act on the UI: click (public NSEvent path), perform (-performClick:) and sendaction (-sendAction:to:from:).
#import "uidebug.h"

// Top-most visible window whose frame contains the screen point, or nil; Example (#bybylang): for w in orderedWindows: if w.visible and w.frame.contains(p): return w
static NSWindow *UIDWindowAtPoint(NSPoint screenPoint) {
    for (NSWindow *window in UIDOrderedWindows()) {
        if ([window isVisible] && NSPointInRect(screenPoint, [window frame])) return window;
    }
    return nil;
}

// Deepest view under a screen point inside a window; Example (#bybylang): window.contentView.superview.hitTest(screenToWindow(window, p))
static NSView *UIDHitInWindow(NSWindow *window, NSPoint screenPoint) {
    NSPoint p = UIDScreenToWindow(window, screenPoint);
    NSView *content = [window contentView];
    NSView *top = [content superview];
    return top ? [top hitTest: p] : [content hitTest: p];
}

// Parses "<x> <y>" or "<viewid>" into a screen point; for a view id it also returns the target view; Example (#bybylang): if words.len == 2: p = point(parseFloat(words[0]), parseFloat(words[1])) else: target = findViewByID(words[0])
static BOOL UIDParseTarget(UIDArgs *args, NSPoint *point, NSView **target, NSString **err) {
    NSUInteger n = [args->positional count];
    if (n == 2) {
        *point = NSMakePoint([[args->positional objectAtIndex: 0] doubleValue], [[args->positional objectAtIndex: 1] doubleValue]);
        return YES;
    }
    if (n == 1) {
        NSView *view = UIDFindViewByID([args->positional objectAtIndex: 0], err);
        if (view == nil) return NO;
        NSRect r = UIDViewScreenRect(view);
        if (NSIsEmptyRect(r)) {
            if (err) *err = [NSString stringWithFormat: @"view %@ has an empty or off-window frame %@", UIDViewID(view), NSStringFromRect(r)];
            return NO;
        }
        *target = view;
        *point = NSMakePoint(NSMidX(r), NSMidY(r));
        return YES;
    }
    if (err) *err = @"usage: <x> <y> (screen coordinates) or <viewid>";
    return NO;
}

// The click command: delivers a click at a point or on a view by id; Example (#bybylang): let v = hitInWindow(w, p); v.performClick()
NSString *UIDCmdClick(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSPoint point = NSZeroPoint;
    NSView *target = nil;
    if (!UIDParseTarget(args, &point, &target, err)) return nil;
    NSWindow *window = UIDWindowAtPoint(point);
    if (window == nil) {
        if (err) *err = [NSString stringWithFormat: @"no visible window contains the screen point (%g,%g)", point.x, point.y];
        return nil;
    }
    NSView *hit = UIDHitInWindow(window, point);
    NSPoint inWindow = UIDScreenToWindow(window, point);
    NSTimeInterval now = [[NSProcessInfo processInfo] systemUptime];
    NSEvent *down = [NSEvent mouseEventWithType: NSEventTypeLeftMouseDown location: inWindow modifierFlags: 0 timestamp: now
                                   windowNumber: [window windowNumber] context: nil eventNumber: 0 clickCount: 1 pressure: 1.0];
    NSEvent *up = [NSEvent mouseEventWithType: NSEventTypeLeftMouseUp location: inWindow modifierFlags: 0 timestamp: now + 0.05
                                 windowNumber: [window windowNumber] context: nil eventNumber: 0 clickCount: 1 pressure: 0.0];
    if (down == nil || up == nil) {
        if (err) *err = @"+[NSEvent mouseEventWithType:...] returned nil";
        return nil;
    }
    // The mouse-up goes into the queue first, so that a control that tracks the mouse inside -mouseDown: finds it.
    [NSApp postEvent: up atStart: NO];
    [NSApp sendEvent: down];
    NSMutableString *out = [NSMutableString stringWithFormat: @"sent mouseDown + mouseUp at screen (%g,%g) to window[%ld] \"%@\"; view under the point: <%@ %@>\n",
                            point.x, point.y, (long) UIDWindowIndex(window), [window title], UIDClassName(hit), UIDViewID(hit)];
    if (target && hit != target && ![hit isDescendantOf: target]) {
        [out appendFormat: @"warning: the requested view <%@ %@> is not what is under that point; the click went to the view above\n",
            UIDClassName(target), UIDViewID(target)];
    }
    [out appendString: @"the effect (target-action, drawing) may happen after this returns; use 'trace' to follow it\n"];
    return out;
}

// Resolves a single view id argument to a control; Example (#bybylang): let v = findViewByID(args[0]); if v is NSControl: return v
static NSControl *UIDControlArg(UIDArgs *args, NSString **err) {
    if ([args->positional count] != 1) {
        if (err) *err = @"usage: <viewid>";
        return nil;
    }
    NSView *view = UIDFindViewByID([args->positional objectAtIndex: 0], err);
    if (view == nil) return nil;
    if (![view isKindOfClass: [NSControl class]]) {
        if (err) *err = [NSString stringWithFormat: @"view %@ is a %@, not an NSControl", UIDViewID(view), UIDClassName(view)];
        return nil;
    }
    return (NSControl *) view;
}

// The perform command: sends -performClick: to a button; Example (#bybylang): button.performClick(nil)
NSString *UIDCmdPerform(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSControl *control = UIDControlArg(args, err);
    if (control == nil) return nil;
    if (![control isKindOfClass: [NSButton class]]) {
        if (err) *err = [NSString stringWithFormat: @"%@ is not an NSButton; -performClick: is only meaningful for buttons (use sendaction)", UIDClassName(control)];
        return nil;
    }
    if (![control isEnabled]) {
        if (err) *err = @"the button is disabled; -performClick: would do nothing";
        return nil;
    }
    [control performClick: nil];
    return [NSString stringWithFormat: @"called -performClick: on <%@ %@> (action=%@)\n", UIDClassName(control), UIDViewID(control),
            [control action] ? NSStringFromSelector([control action]) : @"nil"];
}

// The sendaction command: sends an action selector to a target on behalf of a control; Example (#bybylang): control.sendAction(sel, to = target)
NSString *UIDCmdSendAction(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSControl *control = UIDControlArg(args, err);
    if (control == nil) return nil;
    SEL action = [control action];
    if (action == NULL) {
        if (err) *err = @"the control has no action";
        return nil;
    }
    BOOL handled = [NSApp sendAction: action to: [control target] from: control];
    return [NSString stringWithFormat: @"-[NSApplication sendAction:%@ to:%@ from:<%@ %@>] returned %@\n", NSStringFromSelector(action),
            [control target] ? UIDClassName([control target]) : @"nil (first responder chain)", UIDClassName(control), UIDViewID(control),
            handled ? @"YES" : @"NO (no responder handled it)"];
}
