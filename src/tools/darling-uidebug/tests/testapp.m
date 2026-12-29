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

// A small AppKit program for trying darling-uidebug: normal, hidden, transparent and covered controls, a text field,
// a label and a view that draws a solid colour. Prints "action: <name>" on stdout when a button acts.
#import <Cocoa/Cocoa.h>

@interface ColorView : NSView
@end
@implementation ColorView
// Fills the view with a solid colour; Example (#bybylang): fill(bounds, color)
- (void) drawRect: (NSRect) dirty {
    [[NSColor colorWithCalibratedRed: 0.9 green: 0.2 blue: 0.1 alpha: 1.0] setFill];
    NSRectFill([self bounds]);
}
@end

@interface Controller : NSObject
- (void) normalPressed: (id) sender;
- (void) hiddenPressed: (id) sender;
- (void) transparentPressed: (id) sender;
- (void) freeze: (id) sender;
- (void) crash: (id) sender;
- (void) raise: (id) sender;
- (void) raiseInBackground: (id) sender;
@end
@implementation Controller
// Action of the normal button; Example (#bybylang): echo "action: normalPressed"
- (void) normalPressed: (id) sender { printf("action: normalPressed\n"); fflush(stdout); }
// Action of the hidden button; Example (#bybylang): echo "action: hiddenPressed"
- (void) hiddenPressed: (id) sender { printf("action: hiddenPressed\n"); fflush(stdout); }
// Action of the transparent button; Example (#bybylang): echo "action: transparentPressed"
- (void) transparentPressed: (id) sender { printf("action: transparentPressed\n"); fflush(stdout); }
// Blocks the main thread for a while, to try the watchdog; Example (#bybylang): sleep(8000)
- (void) freeze: (id) sender { sleep(8); }
// Dereferences a null pointer, to try the fatal-signal log; Example (#bybylang): cast[ptr int](nil)[] = 1
- (void) crash: (id) sender { *(volatile int *) 0 = 1; }
// Raises an exception nobody catches, to try the exception log; Example (#bybylang): raise newException(ValueError, "raised on request")
- (void) raise: (id) sender { [NSException raise: @"UIDTestException" format: @"raised on request"]; }
// Raises the same exception on a secondary thread, where nothing catches it; Example (#bybylang): spawn(raiseAction)
- (void) raiseInBackground: (id) sender { [self performSelectorInBackground: @selector(raise:) withObject: nil]; }
@end

// Builds the window with the test controls and runs the application; Example (#bybylang): let w = newWindow(); w.add(controls); app.run()
int main(int argc, char **argv) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];
        Controller *controller = [[Controller alloc] init];
        NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(200, 200, 420, 300)
            styleMask: NSWindowStyleMaskTitled | NSWindowStyleMaskClosable backing: NSBackingStoreBuffered defer: NO];
        [window setTitle: @"uidebug test"];
        NSView *content = [window contentView];

        NSButton *normal = [[NSButton alloc] initWithFrame: NSMakeRect(20, 250, 120, 28)];
        [normal setTitle: @"Normal"];
        [normal setTarget: controller];
        [normal setAction: @selector(normalPressed:)];
        [content addSubview: normal];

        NSBox *box = [[NSBox alloc] initWithFrame: NSMakeRect(420, 200, 160, 90)];
        [box setTitle: @"Group"];
        NSButton *inBox = [[NSButton alloc] initWithFrame: NSMakeRect(10, 10, 100, 28)];
        [inBox setTitle: @"In box"];
        [[box contentView] addSubview: inBox];
        [content addSubview: box];

        NSButton *hidden = [[NSButton alloc] initWithFrame: NSMakeRect(150, 250, 120, 28)];
        [hidden setTitle: @"Hidden"];
        [hidden setTarget: controller];
        [hidden setAction: @selector(hiddenPressed:)];
        [hidden setHidden: YES];
        [content addSubview: hidden];

        NSButton *transparent = [[NSButton alloc] initWithFrame: NSMakeRect(280, 250, 120, 28)];
        [transparent setTitle: @"Transparent"];
        [transparent setTarget: controller];
        [transparent setAction: @selector(transparentPressed:)];
        [transparent setAlphaValue: 0.0];
        [content addSubview: transparent];

        NSTextField *field = [[NSTextField alloc] initWithFrame: NSMakeRect(20, 200, 200, 24)];
        [field setStringValue: @"editable text"];
        [content addSubview: field];

        NSTextField *label = [[NSTextField alloc] initWithFrame: NSMakeRect(240, 200, 160, 24)];
        [label setStringValue: @"a label"];
        [label setEditable: NO];
        [label setBezeled: NO];
        [label setDrawsBackground: NO];
        [content addSubview: label];

        ColorView *color = [[ColorView alloc] initWithFrame: NSMakeRect(20, 20, 380, 150)];
        [content addSubview: color];

        // A button hidden underneath the colour view: reported as covered.
        NSButton *covered = [[NSButton alloc] initWithFrame: NSMakeRect(40, 40, 100, 28)];
        [covered setTitle: @"Covered"];
        [content addSubview: covered positioned: NSWindowBelow relativeTo: color];

        [window makeKeyAndOrderFront: nil];
        [NSApp activateIgnoringOtherApps: YES];
        // Optional misbehaviour for trying the diagnostics: --freeze, --crash, --raise or --raise-bg, 6 seconds after start.
        for (int i = 1; i < argc; i++) {
            SEL selector = strcmp(argv[i], "--freeze") == 0 ? @selector(freeze:) : strcmp(argv[i], "--crash") == 0 ? @selector(crash:) :
                strcmp(argv[i], "--raise") == 0 ? @selector(raise:) :
                strcmp(argv[i], "--raise-bg") == 0 ? @selector(raiseInBackground:) : NULL;
            if (selector) [controller performSelector: selector withObject: nil afterDelay: 6.0];
        }
        [NSApp run];
    }
    return 0;
}
