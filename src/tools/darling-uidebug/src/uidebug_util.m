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

// Shared helpers of libdarlinguidebug: argument parsing, window and view lookup, geometry, JSON and main-thread hand-off.
#import "uidebug.h"
#import <math.h>
#import <pthread.h>

@implementation UIDArgs
// Splits words into --json, --flag, --name=value and positional words.
+ (UIDArgs *) argsFromWords: (NSArray *) words {
    UIDArgs *args = [[[UIDArgs alloc] init] autorelease];
    args->positional = [[NSMutableArray alloc] init];
    args->flags = [[NSMutableSet alloc] init];
    args->options = [[NSMutableDictionary alloc] init];
    for (NSString *word in words) {
        if ([word isEqualToString: @"--json"]) {
            args->json = YES;
        } else if ([word hasPrefix: @"--"] && [word length] > 2) {
            NSRange eq = [word rangeOfString: @"="];
            if (eq.location != NSNotFound) {
                [args->options setObject: [word substringFromIndex: eq.location + 1]
                                  forKey: [word substringWithRange: NSMakeRange(2, eq.location - 2)]];
            } else {
                [args->flags addObject: [word substringFromIndex: 2]];
            }
        } else {
            [args->positional addObject: word];
        }
    }
    return args;
}
- (void) dealloc {
    [positional release];
    [flags release];
    [options release];
    [super dealloc];
}
@end

BOOL UIDRequireApp(NSString **err) {
    if (NSApp != nil) return YES;
    if (err) *err = @"NSApplication has not been created in this process yet (no windows exist)";
    return NO;
}

NSArray *UIDAllWindows(void) {
    return NSApp ? [NSApp windows] : @[];
}

NSArray *UIDOrderedWindows(void) {
    if (NSApp == nil) return @[];
    if ([NSApp respondsToSelector: @selector(orderedWindows)]) return [NSApp orderedWindows];
    return [NSApp windows];
}

NSInteger UIDWindowIndex(NSWindow *window) {
    return (NSInteger) [UIDAllWindows() indexOfObjectIdenticalTo: window];
}

NSWindow *UIDWindowArg(NSString *arg, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    NSString *digits = arg;
    if ([digits hasPrefix: @"w"] || [digits hasPrefix: @"#"]) digits = [digits substringFromIndex: 1];
    NSScanner *scanner = [NSScanner scannerWithString: digits];
    NSInteger index = 0;
    if (![scanner scanInteger: &index] || ![scanner isAtEnd]) {
        if (err) *err = [NSString stringWithFormat: @"'%@' is not a window index (use the window[N] numbers printed by 'tree')", arg];
        return nil;
    }
    NSArray *windows = UIDAllWindows();
    if (index < 0 || index >= (NSInteger) [windows count]) {
        if (err) *err = [NSString stringWithFormat: @"window index %ld out of range (the application has %lu windows)",
                         (long) index, (unsigned long) [windows count]];
        return nil;
    }
    return [windows objectAtIndex: (NSUInteger) index];
}

NSString *UIDViewID(id object) {
    return [NSString stringWithFormat: @"%p", object];
}

NSView *UIDFindViewByID(NSString *identifier, NSString **err) {
    if (!UIDRequireApp(err)) return nil;
    __block NSView *found = nil;
    for (NSWindow *window in UIDAllWindows()) {
        NSView *root = [window contentView];
        if (root == nil) continue;
        UIDWalkViews(root, ^(NSView *view, NSView *parent, int depth) {
            if (found == nil && [UIDViewID(view) isEqualToString: identifier]) found = view;
        });
        if (found) return found;
    }
    if (err) *err = [NSString stringWithFormat: @"no live view with id %@ (ids come from 'tree' or 'buttons' and change when views are recreated)", identifier];
    return nil;
}

NSRect UIDViewScreenRect(NSView *view) {
    NSWindow *window = [view window];
    if (window == nil) return NSZeroRect;
    NSRect inWindow = [view convertRect: [view bounds] toView: nil];
    NSRect frame = [window frame];
    return NSMakeRect(frame.origin.x + inWindow.origin.x, frame.origin.y + inWindow.origin.y,
                      inWindow.size.width, inWindow.size.height);
}

NSPoint UIDScreenToWindow(NSWindow *window, NSPoint screenPoint) {
    NSRect frame = [window frame];
    return NSMakePoint(screenPoint.x - frame.origin.x, screenPoint.y - frame.origin.y);
}

BOOL UIDWalkViews(NSView *root, void (^visit)(NSView *view, NSView *parent, int depth)) {
    enum { kMaxNodes = 200000, kMaxDepth = 512 };
    __block int count = 0;
    __block BOOL complete = YES;
    __block void (^step)(NSView *, NSView *, int) = nil;
    void (^stepBlock)(NSView *, NSView *, int) = ^(NSView *view, NSView *parent, int depth) {
        if (!complete) return;
        if (count >= kMaxNodes || depth > kMaxDepth) { complete = NO; return; }
        if ([NSStringFromClass([view class]) isEqualToString: @"UIDHighlightOverlayView"]) return;
        count++;
        visit(view, parent, depth);
        for (NSView *child in [[[view subviews] copy] autorelease]) step(child, view, depth + 1);
    };
    step = [stepBlock copy];
    step(root, nil, 0);
    [step release];
    step = nil;
    return complete;
}

id UIDNumber(double value) {
    if (!isfinite(value)) return [NSNull null];
    return [NSNumber numberWithDouble: value];
}

NSArray *UIDRectModel(NSRect rect) {
    return @[UIDNumber(rect.origin.x), UIDNumber(rect.origin.y), UIDNumber(rect.size.width), UIDNumber(rect.size.height)];
}

NSString *UIDRectText(NSArray *rect) {
    if ([rect count] != 4) return @"?";
    return [NSString stringWithFormat: @"{%g,%g %gx%g}", [[rect objectAtIndex: 0] doubleValue], [[rect objectAtIndex: 1] doubleValue],
            [[rect objectAtIndex: 2] doubleValue], [[rect objectAtIndex: 3] doubleValue]];
}

NSString *UIDClassName(id object) {
    return object ? NSStringFromClass([object class]) : @"nil";
}

NSString *UIDJSON(id model, NSString **err) {
    if (![NSJSONSerialization isValidJSONObject: model]) {
        if (err) *err = @"internal error: the result cannot be represented as JSON";
        return nil;
    }
    NSError *error = nil;
    NSData *data = [NSJSONSerialization dataWithJSONObject: model options: NSJSONWritingPrettyPrinted error: &error];
    if (data == nil) {
        if (err) *err = [NSString stringWithFormat: @"JSON serialisation failed: %@", error];
        return nil;
    }
    return [[[NSString alloc] initWithData: data encoding: NSUTF8StringEncoding] autorelease];
}

// Shared state of one hand-off, so that a timed-out caller can leave the block to run harmlessly later.
@interface UIDMainJob : NSObject {
@public
    dispatch_semaphore_t done;
    void (^work)(void);
    BOOL abandoned;
}
@end
@implementation UIDMainJob
- (void) dealloc {
    dispatch_release(done);
    [work release];
    [super dealloc];
}
@end

BOOL UIDRunOnMain(double timeoutSeconds, void (^work)(void)) {
    if (pthread_main_np()) {
        @autoreleasepool { work(); }
        return YES;
    }
    UIDMainJob *job = [[UIDMainJob alloc] init];
    job->done = dispatch_semaphore_create(0);
    job->work = [work copy];
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
        @autoreleasepool {
            if (!job->abandoned) job->work();
        }
        dispatch_semaphore_signal(job->done);
    });
    CFRunLoopWakeUp(CFRunLoopGetMain());
    long waited = dispatch_semaphore_wait(job->done, dispatch_time(DISPATCH_TIME_NOW, (int64_t) (timeoutSeconds * NSEC_PER_SEC)));
    if (waited != 0) job->abandoned = YES;
    [job release];
    return waited == 0;
}

double UIDUptime(void) {
    static NSTimeInterval start;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ start = [[NSProcessInfo processInfo] systemUptime]; });
    return [[NSProcessInfo processInfo] systemUptime] - start;
}
