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

// The read-only inspection commands: tree, buttons, hit and layers.
#import "uidebug.h"
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <objc/message.h>

// ---------------------------------------------------------------- models

// Calls a zero-argument object-returning selector when the object implements it (accessors that older AppKits lack); Example (#bybylang): if obj.respondsTo(sel): obj.perform(sel)
static id UIDOptionalObject(id object, NSString *selectorName) {
    SEL selector = NSSelectorFromString(selectorName);
    if (![object respondsToSelector: selector]) return nil;
    id (*call)(id, SEL) = (id (*)(id, SEL)) objc_msgSend;
    return call(object, selector);
}

// Product of the alpha values of a view and its ancestors; also reports the first view with alpha 0; Example (#bybylang): var a = 1.0; for v in chain(view): a = a * v.alpha
static double UIDEffectiveAlpha(NSView *view, NSView **zeroAt) {
    double alpha = 1.0;
    for (NSView *v = view; v != nil; v = [v superview]) {
        double own = [v respondsToSelector: @selector(alphaValue)] ? [v alphaValue] : 1.0;
        if (own <= 0.0 && zeroAt && *zeroAt == nil) *zeroAt = v;
        alpha *= own;
    }
    return alpha;
}

// Short description of what a CALayer's contents property holds; Example (#bybylang): if c is CGImage: "CGImage" else: className(c)
static NSString *UIDContentsKind(id contents) {
    if (contents == nil) return nil;
    if (CFGetTypeID((CFTypeRef) contents) == CGImageGetTypeID()) {
        CGImageRef image = (CGImageRef) contents;
        return [NSString stringWithFormat: @"CGImage %zux%zu", CGImageGetWidth(image), CGImageGetHeight(image)];
    }
    return NSStringFromClass([contents class]);
}

// Extra properties of the common non-button view kinds: text fields and views, image views, pop-up buttons, segmented controls; Example (#bybylang): if v is NSTextField: m["text"] = v.stringValue
static void UIDAddKindDetails(NSView *view, NSMutableDictionary *m) {
    if ([view isKindOfClass: [NSTextField class]]) {
        NSTextField *field = (NSTextField *) view;
        [m setObject: @([field isEditable]) forKey: @"editable"];
        [m setObject: @([field isBezeled]) forKey: @"bezeled"];
        [m setObject: @([field drawsBackground]) forKey: @"drawsBackground"];
        NSString *placeholder = UIDOptionalObject(field, @"placeholderString");
        if ([placeholder isKindOfClass: [NSString class]]) [m setObject: placeholder forKey: @"placeholder"];
        NSFont *font = [field font];
        if (font) [m setObject: [NSString stringWithFormat: @"%@ %g", [font fontName], [font pointSize]] forKey: @"font"];
    }
    if ([view isKindOfClass: [NSTextView class]]) {
        NSString *text = [(NSTextView *) view string] ?: @"";
        [m setObject: @([text length]) forKey: @"textLength"];
        [m setObject: [text length] > 120 ? [[text substringToIndex: 120] stringByAppendingString: @"..."] : text forKey: @"text"];
        [m setObject: @([(NSTextView *) view isEditable]) forKey: @"editable"];
    }
    if ([view isKindOfClass: [NSImageView class]]) {
        NSImage *image = [(NSImageView *) view image];
        if (image) {
            NSSize size = [image size];
            [m setObject: [NSString stringWithFormat: @"%@ %gx%g", [image name] ?: @"(unnamed)", size.width, size.height] forKey: @"image"];
        } else {
            [m setObject: @"nil" forKey: @"image"];
        }
    }
    if ([view isKindOfClass: [NSPopUpButton class]]) {
        NSPopUpButton *popUp = (NSPopUpButton *) view;
        [m setObject: @([popUp numberOfItems]) forKey: @"itemCount"];
        [m setObject: [popUp titleOfSelectedItem] ?: @"nil" forKey: @"selectedItem"];
    }
    if ([view isKindOfClass: [NSSegmentedControl class]]) {
        NSSegmentedControl *segments = (NSSegmentedControl *) view;
        NSMutableArray *labels = [NSMutableArray array];
        // Loops i over the items; Example (#bybylang): for i in 0 ..< n
        for (NSInteger i = 0; i < [segments segmentCount]; i++) [labels addObject: [segments labelForSegment: i] ?: @""];
        [m setObject: labels forKey: @"segments"];
        [m setObject: @([segments selectedSegment]) forKey: @"selectedSegment"];
    }
    // Value, range and size of controls that only exist in some AppKit versions; looked up by name and selector.
    id value = view;
    Class sliderClass = NSClassFromString(@"NSSlider");
    Class stepperClass = NSClassFromString(@"NSStepper");
    if ((sliderClass && [view isKindOfClass: sliderClass]) || (stepperClass && [view isKindOfClass: stepperClass])) {
        [m setObject: @([value doubleValue]) forKey: @"value"];
        if ([value respondsToSelector: @selector(minValue)]) [m setObject: @([value minValue]) forKey: @"min"];
        if ([value respondsToSelector: @selector(maxValue)]) [m setObject: @([value maxValue]) forKey: @"max"];
    }
    Class progressClass = NSClassFromString(@"NSProgressIndicator");
    if (progressClass && [view isKindOfClass: progressClass]) {
        [m setObject: @([value doubleValue]) forKey: @"value"];
        [m setObject: @([value minValue]) forKey: @"min"];
        [m setObject: @([value maxValue]) forKey: @"max"];
        [m setObject: @([value isIndeterminate]) forKey: @"indeterminate"];
    }
    Class tableClass = NSClassFromString(@"NSTableView");
    if (tableClass && [view isKindOfClass: tableClass]) {
        [m setObject: @([value numberOfRows]) forKey: @"rows"];
        [m setObject: @([value numberOfColumns]) forKey: @"columns"];
        [m setObject: @([value selectedRow]) forKey: @"selectedRow", @"tabs", @"selectedTab", @"verticalDividers", @"panes", @"orientation", @"spacing", @"arranged"];
    }
    // Containers that only some AppKit versions have are looked up by name, like the controls above.
    Class tabClass = NSClassFromString(@"NSTabView");
    if (tabClass && [view isKindOfClass: tabClass]) {
        // Number of tabs and the label of the selected one; Example (#bybylang): m["tabs"] = tabView.items.len
        [m setObject: @([value numberOfTabViewItems]) forKey: @"tabs"];
        id selected = [value selectedTabViewItem];
        [m setObject: [selected label] ?: @"nil" forKey: @"selectedTab"];
    }
    Class splitClass = NSClassFromString(@"NSSplitView");
    if (splitClass && [view isKindOfClass: splitClass]) {
        // Orientation and number of panes; Example (#bybylang): m["panes"] = splitView.subviews.len
        [m setObject: @([value isVertical]) forKey: @"verticalDividers"];
        [m setObject: @([[view subviews] count]) forKey: @"panes"];
    }
    Class stackClass = NSClassFromString(@"NSStackView");
    if (stackClass && [view isKindOfClass: stackClass]) {
        // Orientation, spacing and arranged views of a stack; Example (#bybylang): m["spacing"] = stack.spacing
        [m setObject: @([value orientation]) forKey: @"orientation"];
        [m setObject: @([value spacing]) forKey: @"spacing"];
        [m setObject: @([[value arrangedSubviews] count]) forKey: @"arranged"];
    }
    if ([view isKindOfClass: [NSBox class]]) {
        NSBox *box = (NSBox *) view;
        [m setObject: [box title] ?: @"" forKey: @"boxTitle"];
        NSView *content = [box contentView];
        [m setObject: content ? [NSString stringWithFormat: @"%@ %@", UIDClassName(content), UIDViewID(content)] : @"nil" forKey: @"contentView"];
    }
    if ([view isKindOfClass: [NSScrollView class]]) {
        NSView *document = [(NSScrollView *) view documentView];
        [m setObject: document ? [NSString stringWithFormat: @"%@ %@", UIDClassName(document), UIDViewID(document)] : @"nil" forKey: @"documentView"];
    }
}

// Properties of one view as a dictionary; Example (#bybylang): m["frame"] = rect(v.frame); m["hidden"] = v.hidden
static NSDictionary *UIDViewModel(NSView *view, NSMutableArray *children) {
    NSMutableDictionary *m = [NSMutableDictionary dictionary];
    NSRect frame = [view frame];
    NSRect windowRect = [view convertRect: [view bounds] toView: nil];
    [m setObject: UIDViewID(view) forKey: @"id"];
    [m setObject: UIDClassName(view) forKey: @"class"];
    [m setObject: UIDRectModel(frame) forKey: @"frame"];
    [m setObject: UIDRectModel([view bounds]) forKey: @"bounds"];
    [m setObject: UIDRectModel(windowRect) forKey: @"windowFrame"];
    [m setObject: UIDRectModel(UIDViewScreenRect(view)) forKey: @"screenFrame"];
    [m setObject: @([view isHidden]) forKey: @"hidden"];
    [m setObject: @([view isHiddenOrHasHiddenAncestor]) forKey: @"hiddenOrHasHiddenAncestor"];
    [m setObject: UIDNumber([view respondsToSelector: @selector(alphaValue)] ? [view alphaValue] : 1.0) forKey: @"alpha"];
    [m setObject: @([view isOpaque]) forKey: @"opaque"];
    [m setObject: @([view isFlipped]) forKey: @"flipped"];
    [m setObject: @([view wantsLayer]) forKey: @"wantsLayer"];
    CALayer *layer = [view layer];
    [m setObject: @(layer != nil) forKey: @"hasLayer"];
    if (layer != nil) {
        [m setObject: @([layer contents] != nil) forKey: @"layerHasContents"];
        NSString *kind = UIDContentsKind([layer contents]);
        if (kind) [m setObject: kind forKey: @"layerContents"];
        [m setObject: UIDRectModel(NSRectFromCGRect([layer bounds])) forKey: @"layerBounds"];
    }
    if ([view isKindOfClass: [NSControl class]]) {
        NSControl *control = (NSControl *) view;
        [m setObject: @([control isEnabled]) forKey: @"enabled"];
        SEL action = [control action];
        if (action) [m setObject: NSStringFromSelector(action) forKey: @"action"];
        id target = [control target];
        [m setObject: target ? [NSString stringWithFormat: @"%@ %p", UIDClassName(target), target] : @"nil" forKey: @"target"];
        [m setObject: @([control tag]) forKey: @"tag"];
        // A button's string value is only its state number, so it is left out.
        NSString *stringValue = (![control isKindOfClass: [NSButton class]] && [control respondsToSelector: @selector(stringValue)]) ? [control stringValue] : nil;
        if (stringValue) [m setObject: stringValue forKey: @"stringValue"];
        if ([view isKindOfClass: [NSButton class]]) {
            NSButton *button = (NSButton *) view;
            [m setObject: [button title] ?: @"" forKey: @"title"];
            [m setObject: @((long) [button state]) forKey: @"state"];
        }
    }
    UIDAddKindDetails(view, m);
    NSString *label = UIDOptionalObject(view, @"accessibilityLabel");
    if ([label isKindOfClass: [NSString class]] && [label length]) [m setObject: label forKey: @"accessibilityLabel"];
    NSString *role = UIDOptionalObject(view, @"accessibilityRole");
    if ([role isKindOfClass: [NSString class]] && [role length] && ![role isEqualToString: @"AXUnknown"]) [m setObject: role forKey: @"accessibilityRole"];
    if (children) [m setObject: children forKey: @"subviews"];
    return m;
}

// Builds the nested model of a view and all its subviews; Example (#bybylang): m["subviews"] = view.subviews.map(treeModel)
static NSDictionary *UIDViewTreeModel(NSView *view, int depth, BOOL *truncated) {
    NSMutableArray *children = [NSMutableArray array];
    if (depth > 512) {
        *truncated = YES;
    } else {
        for (NSView *child in [[[view subviews] copy] autorelease]) {
            if ([NSStringFromClass([child class]) isEqualToString: @"UIDHighlightOverlayView"]) continue;
            [children addObject: UIDViewTreeModel(child, depth + 1, truncated)];
        }
    }
    return UIDViewModel(view, children);
}

// Properties of one window, with its view tree when asked; Example (#bybylang): m["title"] = w.title; m["frame"] = rect(w.frame)
static NSDictionary *UIDWindowModel(NSWindow *window, BOOL withTree) {
    NSMutableDictionary *m = [NSMutableDictionary dictionary];
    [m setObject: @(UIDWindowIndex(window)) forKey: @"index"];
    [m setObject: @([window windowNumber]) forKey: @"windowNumber"];
    [m setObject: UIDClassName(window) forKey: @"class"];
    [m setObject: [window title] ?: @"" forKey: @"title"];
    [m setObject: @((long) [window level]) forKey: @"level"];
    [m setObject: @([window isVisible]) forKey: @"visible"];
    [m setObject: @([window isKeyWindow]) forKey: @"key"];
    [m setObject: @([window isMainWindow]) forKey: @"main"];
    [m setObject: @([window isMiniaturized]) forKey: @"miniaturized"];
    [m setObject: @([window isOpaque]) forKey: @"opaque"];
    [m setObject: UIDNumber([window alphaValue]) forKey: @"alpha"];
    [m setObject: @((unsigned long) [window styleMask]) forKey: @"styleMask"];
    [m setObject: UIDRectModel([window frame]) forKey: @"frame"];
    [m setObject: @((long) [UIDOrderedWindows() indexOfObjectIdenticalTo: window]) forKey: @"order"];
    [m setObject: UIDNumber([window backingScaleFactor]) forKey: @"backingScaleFactor"];
    NSScreen *screen = [window screen];
    if (screen) {
        [m setObject: UIDRectModel([screen frame]) forKey: @"screenFrame"];
        [m setObject: UIDNumber([screen backingScaleFactor]) forKey: @"screenScale"];
    } else {
        [m setObject: [NSNull null] forKey: @"screenFrame"];
    }
    id delegate = [window delegate];
    [m setObject: delegate ? UIDClassName(delegate) : @"nil" forKey: @"delegate"];
    NSView *content = [window contentView];
    [m setObject: content ? UIDViewID(content) : @"nil" forKey: @"contentViewID"];
    if (withTree && content) {
        BOOL truncated = NO;
        [m setObject: UIDViewTreeModel(content, 0, &truncated) forKey: @"contentView"];
        if (truncated) [m setObject: @YES forKey: @"treeTruncated"];
    }
    return m;
}

// ---------------------------------------------------------------- text rendering

// Text form of a model value; Example (#bybylang): if v is string: v else: $v
static NSString *UIDText(NSDictionary *m, NSString *key) {
    id v = [m objectForKey: key];
    return [v isKindOfClass: [NSString class]] ? v : [v description];
}

// Adds the text line of a view, indented by depth; Example (#bybylang): out.add("  ".repeat(depth) & describe(v))
static void UIDAppendView(NSMutableString *out, NSDictionary *v, int depth) {
    NSMutableString *line = [NSMutableString string];
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (int i = 0; i < depth; i++) [line appendString: @"  "];
    [line appendFormat: @"<%@ %@> frame=%@ win=%@ screen=%@", UIDText(v, @"class"), UIDText(v, @"id"),
        UIDRectText([v objectForKey: @"frame"]), UIDRectText([v objectForKey: @"windowFrame"]), UIDRectText([v objectForKey: @"screenFrame"])];
    if ([[v objectForKey: @"hidden"] boolValue]) [line appendString: @" HIDDEN"];
    else if ([[v objectForKey: @"hiddenOrHasHiddenAncestor"] boolValue]) [line appendString: @" HIDDEN-BY-ANCESTOR"];
    double alpha = [[v objectForKey: @"alpha"] doubleValue];
    if (alpha != 1.0) [line appendFormat: @" alpha=%g", alpha];
    if (![[v objectForKey: @"opaque"] boolValue]) [line appendString: @" non-opaque"];
    if ([[v objectForKey: @"wantsLayer"] boolValue] || [[v objectForKey: @"hasLayer"] boolValue]) {
        [line appendFormat: @" layer(wants=%d contents=%@ bounds=%@)", [[v objectForKey: @"wantsLayer"] boolValue],
            [v objectForKey: @"layerContents"] ?: ([[v objectForKey: @"layerHasContents"] boolValue] ? @"yes" : @"nil"),
            UIDRectText([v objectForKey: @"layerBounds"])];
    }
    if ([v objectForKey: @"enabled"]) {
        [line appendFormat: @" control(enabled=%d tag=%@ target=%@ action=%@", [[v objectForKey: @"enabled"] boolValue],
            UIDText(v, @"tag"), UIDText(v, @"target"), [v objectForKey: @"action"] ?: @"nil"];
        if ([v objectForKey: @"title"]) [line appendFormat: @" title=\"%@\" state=%@", UIDText(v, @"title"), UIDText(v, @"state")];
        if ([v objectForKey: @"stringValue"]) [line appendFormat: @" value=\"%@\"", UIDText(v, @"stringValue")];
        [line appendString: @")"];
    }
    for (NSString *key in @[@"editable", @"placeholder", @"font", @"text", @"image", @"itemCount", @"selectedItem", @"segments", @"selectedSegment", @"documentView", @"boxTitle", @"contentView", @"value", @"min", @"max", @"indeterminate", @"rows", @"columns", @"selectedRow", @"tabs", @"selectedTab", @"verticalDividers", @"panes", @"orientation", @"spacing", @"arranged"]) {
        id value = [v objectForKey: key];
        if (value) [line appendFormat: @" %@=%@", key, [value isKindOfClass: [NSString class]] ? [NSString stringWithFormat: @"\"%@\"", value] :
            ([value isKindOfClass: [NSArray class]] ? [NSString stringWithFormat: @"[%@]", [value componentsJoinedByString: @"|"]] : [value description])];
    }
    if ([v objectForKey: @"accessibilityRole"]) [line appendFormat: @" ax.role=%@", UIDText(v, @"accessibilityRole")];
    if ([v objectForKey: @"accessibilityLabel"]) [line appendFormat: @" ax.label=\"%@\"", UIDText(v, @"accessibilityLabel")];
    [out appendFormat: @"%@\n", line];
    for (NSDictionary *child in [v objectForKey: @"subviews"]) UIDAppendView(out, child, depth + 1);
}

// Adds the text block of a window; Example (#bybylang): out.add(describe(w)); for v in w.views: appendView(v)
static void UIDAppendWindow(NSMutableString *out, NSDictionary *w) {
    [out appendFormat: @"window[%@] number=%@ class=%@ title=\"%@\" level=%@ visible=%d key=%d main=%d miniaturized=%d order=%@ "
        @"scale=%@ screen=%@ frame=%@ alpha=%@ opaque=%d delegate=%@\n",
        UIDText(w, @"index"), UIDText(w, @"windowNumber"), UIDText(w, @"class"), UIDText(w, @"title"), UIDText(w, @"level"),
        [[w objectForKey: @"visible"] boolValue], [[w objectForKey: @"key"] boolValue], [[w objectForKey: @"main"] boolValue],
        [[w objectForKey: @"miniaturized"] boolValue], UIDText(w, @"order"), UIDText(w, @"backingScaleFactor"),
        [[w objectForKey: @"screenFrame"] isKindOfClass: [NSArray class]] ? UIDRectText([w objectForKey: @"screenFrame"]) : @"none",
        UIDRectText([w objectForKey: @"frame"]), UIDText(w, @"alpha"), [[w objectForKey: @"opaque"] boolValue], UIDText(w, @"delegate")];
    NSDictionary *content = [w objectForKey: @"contentView"];
    if (content) {
        [out appendString: @"  contentView:\n"];
        UIDAppendView(out, content, 2);
    } else {
        [out appendString: @"  contentView: nil\n"];
    }
    if ([[w objectForKey: @"treeTruncated"] boolValue]) [out appendString: @"  (tree truncated at depth 512)\n"];
}

// ---------------------------------------------------------------- tree

// The tree command: windows with their view hierarchies; Example (#bybylang): for w in windows: appendWindow(w)
NSString *UIDCmdTree(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSMutableArray *windows = [NSMutableArray array];
    NSWindow *only = nil;
    if ([args->positional count] > 0) {
        only = UIDWindowArg([args->positional objectAtIndex: 0], err);
        if (only == nil) return nil;
    }
    for (NSWindow *window in UIDAllWindows()) {
        if (only && window != only) continue;
        [windows addObject: UIDWindowModel(window, YES)];
    }
    NSDictionary *model = @{@"windows": windows};
    if (args->json) return UIDJSON(model, err);
    NSMutableString *out = [NSMutableString string];
    [out appendFormat: @"%lu window(s)\n", (unsigned long) [windows count]];
    for (NSDictionary *w in windows) UIDAppendWindow(out, w);
    return out;
}

// ---------------------------------------------------------------- buttons

// Why a control cannot be seen or used; an empty array means nothing found; Example (#bybylang): if v.hidden: reasons.add("hidden"); if v.alpha == 0: reasons.add("alpha 0")
static NSArray *UIDHiddenReasons(NSView *control) {
    NSMutableArray *reasons = [NSMutableArray array];
    NSWindow *window = [control window];
    if (window == nil) {
        [reasons addObject: @"not in a window"];
        return reasons;
    }
    if ([control isHidden]) [reasons addObject: @"hidden"];
    if ([control isHiddenOrHasHiddenAncestor] && ![control isHidden]) {
        NSView *culprit = [control superview];
        while (culprit && ![culprit isHidden]) culprit = [culprit superview];
        [reasons addObject: [NSString stringWithFormat: @"ancestor hidden (%@ %@)", UIDClassName(culprit), UIDViewID(culprit)]];
    }
    NSView *zeroAt = nil;
    double alpha = UIDEffectiveAlpha(control, &zeroAt);
    if (alpha <= 0.0) [reasons addObject: [NSString stringWithFormat: @"alpha 0 (at %@ %@)", UIDClassName(zeroAt), UIDViewID(zeroAt)]];
    NSRect frame = [control frame];
    if (frame.size.width <= 0 || frame.size.height <= 0) [reasons addObject: @"empty frame"];
    if (![window isVisible]) [reasons addObject: @"window not visible"];
    if ([window isMiniaturized]) [reasons addObject: @"window miniaturized"];
    if ([control isKindOfClass: [NSControl class]] && ![(NSControl *) control isEnabled]) [reasons addObject: @"disabled"];
    if ([reasons count] > 0 && ![[reasons objectAtIndex: 0] isEqualToString: @"disabled"]) return reasons;
    NSRect visible = [control visibleRect];
    if (NSIsEmptyRect(visible)) {
        [reasons addObject: @"clipped away by ancestors (visibleRect empty)"];
        return reasons;
    }
    // Covering is judged at the centre of the visible part: first by hit-testing the window, then by windows in front.
    NSRect inWindow = [control convertRect: visible toView: nil];
    NSPoint centre = NSMakePoint(NSMidX(inWindow), NSMidY(inWindow));
    NSView *superOfContent = [[window contentView] superview];
    NSView *hit = superOfContent ? [superOfContent hitTest: centre] : [[window contentView] hitTest: centre];
    if (hit == nil) {
        [reasons addObject: @"hit-test at its centre finds no view"];
    } else if (hit != control && ![hit isDescendantOf: control]) {
        [reasons addObject: [NSString stringWithFormat: @"covered by %@ %@", UIDClassName(hit), UIDViewID(hit)]];
    }
    NSPoint screenPoint = NSMakePoint([window frame].origin.x + centre.x, [window frame].origin.y + centre.y);
    for (NSWindow *other in UIDOrderedWindows()) {
        if (other == window) break;
        if ([other isVisible] && NSPointInRect(screenPoint, [other frame])) {
            [reasons addObject: [NSString stringWithFormat: @"covered by window[%ld] \"%@\"", (long) UIDWindowIndex(other), [other title]]];
            break;
        }
    }
    return reasons;
}

// The buttons command: lists controls and boxes with the reasons they may not be usable; Example (#bybylang): for v in walk(w): if v is NSControl: rows.add(model(v))
NSString *UIDCmdButtons(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    BOOL onlyHidden = [args->flags containsObject: @"hidden"];
    BOOL buttonsOnly = [args->flags containsObject: @"buttons-only"];
    NSWindow *only = nil;
    if ([args->positional count] > 0) {
        only = UIDWindowArg([args->positional objectAtIndex: 0], err);
        if (only == nil) return nil;
    }
    NSMutableArray *rows = [NSMutableArray array];
    for (NSWindow *window in UIDAllWindows()) {
        if (only && window != only) continue;
        NSView *root = [window contentView];
        if (root == nil) continue;
        UIDWalkViews(root, ^(NSView *view, NSView *parent, int depth) {
            if (![view isKindOfClass: [NSControl class]] && ![view isKindOfClass: [NSBox class]]) return;
            if (buttonsOnly && ![view isKindOfClass: [NSButton class]]) return;
            NSArray *reasons = UIDHiddenReasons(view);
            BOOL problem = NO;
            for (NSString *r in reasons) if (![r isEqualToString: @"disabled"]) problem = YES;
            if (onlyHidden && !problem) return;
            NSMutableDictionary *m = [NSMutableDictionary dictionaryWithDictionary: UIDViewModel(view, nil)];
            [m setObject: @(UIDWindowIndex(window)) forKey: @"window"];
            [m setObject: reasons forKey: @"reasons"];
            [m setObject: @(problem) forKey: @"notVisible"];
            [rows addObject: m];
        });
    }
    if (args->json) return UIDJSON(@{@"controls": rows}, err);
    NSMutableString *out = [NSMutableString stringWithFormat: @"%lu control(s)%@\n", (unsigned long) [rows count],
                            onlyHidden ? @" that are hidden, covered, clipped or empty" : @""];
    for (NSDictionary *m in rows) {
        [out appendFormat: @"window[%@] <%@ %@> screen=%@ enabled=%d", UIDText(m, @"window"), UIDText(m, @"class"), UIDText(m, @"id"),
            UIDRectText([m objectForKey: @"screenFrame"]), [[m objectForKey: @"enabled"] boolValue]];
        if ([m objectForKey: @"title"]) [out appendFormat: @" title=\"%@\"", UIDText(m, @"title")];
        if ([m objectForKey: @"stringValue"]) [out appendFormat: @" value=\"%@\"", UIDText(m, @"stringValue")];
        [out appendFormat: @" action=%@ target=%@", [m objectForKey: @"action"] ?: @"nil", UIDText(m, @"target")];
        NSArray *reasons = [m objectForKey: @"reasons"];
        if ([reasons count]) [out appendFormat: @" -- %@: %@", [[m objectForKey: @"notVisible"] boolValue] ? @"NOT VISIBLE" : @"note",
                              [reasons componentsJoinedByString: @"; "]];
        [out appendString: @"\n"];
    }
    return out;
}

// ---------------------------------------------------------------- hit

// The hit command: the view stack under a screen point; Example (#bybylang): v = window.hitTest(p); while v != nil: stack.add(v); v = v.superview
NSString *UIDCmdHit(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    if ([args->positional count] != 2) {
        if (err) *err = @"usage: hit <x> <y>   (screen coordinates, origin at the bottom left of the primary screen)";
        return nil;
    }
    double x = [[args->positional objectAtIndex: 0] doubleValue], y = [[args->positional objectAtIndex: 1] doubleValue];
    NSPoint screenPoint = NSMakePoint(x, y);
    NSMutableArray *results = [NSMutableArray array];
    for (NSWindow *window in UIDOrderedWindows()) {
        if (![window isVisible] || !NSPointInRect(screenPoint, [window frame])) continue;
        NSPoint p = UIDScreenToWindow(window, screenPoint);
        NSView *content = [window contentView];
        NSView *top = [content superview];
        NSView *hit = top ? [top hitTest: p] : [content hitTest: p];
        NSMutableArray *chain = [NSMutableArray array];
        for (NSView *v = hit; v != nil; v = [v superview]) {
            [chain addObject: @{@"id": UIDViewID(v), @"class": UIDClassName(v), @"screenFrame": UIDRectModel(UIDViewScreenRect(v)),
                                @"hidden": @([v isHidden])}];
        }
        [results addObject: @{@"window": @(UIDWindowIndex(window)), @"title": [window title] ?: @"",
                              @"windowPoint": @[UIDNumber(p.x), UIDNumber(p.y)], @"hit": hit ? UIDViewID(hit) : @"nil", @"chain": chain}];
    }
    if (args->json) return UIDJSON(@{@"point": @[UIDNumber(x), UIDNumber(y)], @"windows": results}, err);
    NSMutableString *out = [NSMutableString stringWithFormat: @"point (%g,%g): %lu visible window(s) contain it, front to back\n",
                            x, y, (unsigned long) [results count]];
    for (NSDictionary *r in results) {
        [out appendFormat: @"window[%@] \"%@\" windowPoint=(%g,%g) hit=%@\n", UIDText(r, @"window"), UIDText(r, @"title"),
            [[[r objectForKey: @"windowPoint"] objectAtIndex: 0] doubleValue], [[[r objectForKey: @"windowPoint"] objectAtIndex: 1] doubleValue],
            UIDText(r, @"hit")];
        for (NSDictionary *c in [r objectForKey: @"chain"]) {
            [out appendFormat: @"    <%@ %@> screen=%@%@\n", UIDText(c, @"class"), UIDText(c, @"id"), UIDRectText([c objectForKey: @"screenFrame"]),
                [[c objectForKey: @"hidden"] boolValue] ? @" HIDDEN" : @""];
        }
    }
    return out;
}

// ---------------------------------------------------------------- layers

// Model of a layer and its sublayers, bounded in depth and size; Example (#bybylang): m["sublayers"] = layer.sublayers.map(layerModel)
static NSDictionary *UIDLayerModel(CALayer *layer, int depth, int *budget) {
    NSMutableDictionary *m = [NSMutableDictionary dictionary];
    [m setObject: UIDClassName(layer) forKey: @"class"];
    [m setObject: UIDRectModel(NSRectFromCGRect([layer frame])) forKey: @"frame"];
    [m setObject: UIDRectModel(NSRectFromCGRect([layer bounds])) forKey: @"bounds"];
    [m setObject: @([layer isHidden]) forKey: @"hidden"];
    [m setObject: UIDNumber([layer opacity]) forKey: @"opacity"];
    [m setObject: @([layer contents] != nil) forKey: @"hasContents"];
    NSString *kind = UIDContentsKind([layer contents]);
    if (kind) [m setObject: kind forKey: @"contents"];
    [m setObject: UIDNumber([layer contentsScale]) forKey: @"contentsScale"];
    [m setObject: @([layer masksToBounds]) forKey: @"masksToBounds"];
    [m setObject: @([layer backgroundColor] != NULL) forKey: @"hasBackgroundColor"];
    id delegate = [layer delegate];
    [m setObject: delegate ? [NSString stringWithFormat: @"%@ %p", UIDClassName(delegate), delegate] : @"nil" forKey: @"delegate"];
    NSMutableArray *subs = [NSMutableArray array];
    for (CALayer *sub in [[[layer sublayers] copy] autorelease]) {
        if (depth >= 256 || *budget <= 0) { [m setObject: @YES forKey: @"truncated"]; break; }
        (*budget)--;
        [subs addObject: UIDLayerModel(sub, depth + 1, budget)];
    }
    [m setObject: subs forKey: @"sublayers"];
    return m;
}

// Adds the text line of a layer, indented by depth; Example (#bybylang): out.add("  ".repeat(depth) & describe(l))
static void UIDAppendLayer(NSMutableString *out, NSDictionary *l, int depth) {
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (int i = 0; i < depth; i++) [out appendString: @"  "];
    [out appendFormat: @"<%@> frame=%@ bounds=%@%@ opacity=%@ contents=%@ scale=%@%@ delegate=%@\n", UIDText(l, @"class"),
        UIDRectText([l objectForKey: @"frame"]), UIDRectText([l objectForKey: @"bounds"]),
        [[l objectForKey: @"hidden"] boolValue] ? @" HIDDEN" : @"", UIDText(l, @"opacity"),
        [l objectForKey: @"contents"] ?: @"nil", UIDText(l, @"contentsScale"),
        [[l objectForKey: @"masksToBounds"] boolValue] ? @" clips" : @"", UIDText(l, @"delegate")];
    for (NSDictionary *sub in [l objectForKey: @"sublayers"]) UIDAppendLayer(out, sub, depth + 1);
}

// The layers command: the layer tree of a window; Example (#bybylang): appendLayer(window.layer, 0)
NSString *UIDCmdLayers(UIDArgs *args, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSWindow *only = nil;
    if ([args->positional count] > 0) {
        only = UIDWindowArg([args->positional objectAtIndex: 0], err);
        if (only == nil) return nil;
    }
    NSMutableArray *windows = [NSMutableArray array];
    for (NSWindow *window in UIDAllWindows()) {
        if (only && window != only) continue;
        NSView *root = [[window contentView] superview] ?: [window contentView];
        CALayer *layer = [root layer];
        NSMutableDictionary *w = [NSMutableDictionary dictionaryWithObjectsAndKeys:
            @(UIDWindowIndex(window)), @"window", [window title] ?: @"", @"title", UIDClassName(root), @"rootView", nil];
        if (layer) {
            int budget = 20000;
            [w setObject: UIDLayerModel(layer, 0, &budget) forKey: @"layer"];
        }
        [windows addObject: w];
    }
    if (args->json) return UIDJSON(@{@"windows": windows}, err);
    NSMutableString *out = [NSMutableString string];
    for (NSDictionary *w in windows) {
        [out appendFormat: @"window[%@] \"%@\" root view %@\n", UIDText(w, @"window"), UIDText(w, @"title"), UIDText(w, @"rootView")];
        NSDictionary *layer = [w objectForKey: @"layer"];
        if (layer) UIDAppendLayer(out, layer, 1);
        else [out appendString: @"  (the root view has no layer: nothing is layer-backed here)\n"];
    }
    return out;
}
