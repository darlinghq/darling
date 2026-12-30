/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// IKImageBrowserView is a documented NSView subclass (Quartz / ImageKit, macOS 10.5+).
// Verifies superclass hierarchy, NSView frame/subview behavior, NSCoding round-trip
// via inherited -[NSView initWithCoder:], and subclass compatibility.
// Build: clang -fno-objc-arc -framework Foundation -framework AppKit -framework Quartz tests/imagekit-browser-view-is-nsview.m
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <Quartz/Quartz.h>
#include <stdio.h>

@interface TestImageBrowserSubclass : IKImageBrowserView
- (NSString *)customTag;
@end

@implementation TestImageBrowserSubclass
- (NSString *)customTag
{
    return @"ok";
}
@end

static int failures;

static void expect(BOOL condition, const char *what)
{
    printf("%s %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    expect([IKImageBrowserView isSubclassOfClass: [NSView class]],
           "IKImageBrowserView is a subclass of NSView");
    expect([TestImageBrowserSubclass isSubclassOfClass: [NSView class]],
           "IKImageBrowserView subclass is a subclass of NSView");

    NSRect initialFrame = NSMakeRect(10, 20, 120, 80);
    IKImageBrowserView *view = [[IKImageBrowserView alloc] initWithFrame: initialFrame];
    expect(view != nil && [view isKindOfClass: [NSView class]],
           "initWithFrame: returns an NSView instance");
    expect(NSEqualRects([view frame], initialFrame),
           "initWithFrame: preserves frame");

    NSView *container = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200)];
    [container addSubview: view];
    expect([view superview] == container,
           "IKImageBrowserView joins an NSView hierarchy");

    [view setFrameSize: NSMakeSize(60, 40)];
    expect(NSEqualSizes([view frame].size, NSMakeSize(60, 40)),
           "IKImageBrowserView resizes via NSView");

    NSData *archived = [NSKeyedArchiver archivedDataWithRootObject: view];
    expect(archived != nil && [archived length] > 0,
           "IKImageBrowserView archives via NSView NSCoding");
    id decoded = archived != nil ? [NSKeyedUnarchiver unarchiveObjectWithData: archived] : nil;
    expect([decoded isKindOfClass: [IKImageBrowserView class]] &&
           [decoded isKindOfClass: [NSView class]],
           "unarchived IKImageBrowserView is an NSView instance");
    expect(decoded != nil && NSEqualSizes([(NSView *)decoded frame].size, NSMakeSize(60, 40)),
           "inherited -[NSView initWithCoder:] restores frame size");

    BOOL raised = NO;
    @try {
        [view performSelector: NSSelectorFromString(@"reloadData")];
    } @catch (NSException *e) {
        (void)e;
        raised = YES;
    }
    expect(!raised, "reloadData does not raise");

    TestImageBrowserSubclass *sub = [[TestImageBrowserSubclass alloc] initWithFrame: initialFrame];
    expect([sub isKindOfClass: [NSView class]] && [[sub customTag] isEqualToString: @"ok"],
           "IKImageBrowserView subclass preserves NSView identity and subclass methods");
    [sub release];

    [view removeFromSuperview];
    expect([view superview] == nil,
           "IKImageBrowserView leaves superview");

    [view release];
    [container release];
    [pool release];
    return failures == 0 ? 0 : 1;
}
