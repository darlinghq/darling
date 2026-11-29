// CFLAGS: -framework AppKit -fno-objc-arc
// Copyright (C) 2026 Lubos Dolezel
//
// Menu key equivalents with a modifier combination: a main menu has an item for Command-S, one for Option-Command-S
// and one for Control-Command-S (the combination of View > Hide Sidebar), and the keys are typed into the window by
// tests/appkit_menu_key_equivalents.sh (xdotool on X11, wtype on Wayland). Each combination must run its own item
// only, Control-S alone and Shift-Command-S must run none, and the key events carry the modifier flags and the unmodified
// character. Prints READY once the window is key, then PASS/FAIL lines after the five keys; exits 1 on a failure.
#import <AppKit/AppKit.h>
#include <stdio.h>

enum { ControlCommand, Command, OptionCommand, Count };
static int hits[Count];
static int failures;

@interface Target : NSObject
- (void)controlCommand:(id)sender;
- (void)command:(id)sender;
- (void)optionCommand:(id)sender;
@end
@implementation Target
- (void)controlCommand:(id)sender { hits[ControlCommand]++; }
- (void)command:(id)sender { hits[Command]++; }
- (void)optionCommand:(id)sender { hits[OptionCommand]++; }
@end

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        Target *target = [[Target alloc] init];
        NSMenu *bar = [[NSMenu alloc] init];
        NSMenuItem *top = [[NSMenuItem alloc] initWithTitle:@"Test" action:NULL keyEquivalent:@""];
        NSMenu *menu = [[NSMenu alloc] initWithTitle:@"Test"];
        SEL actions[Count] = { @selector(controlCommand:), @selector(command:), @selector(optionCommand:) };
        NSEventModifierFlags masks[Count] = { NSEventModifierFlagControl | NSEventModifierFlagCommand, NSEventModifierFlagCommand,
                                              NSEventModifierFlagOption | NSEventModifierFlagCommand };
        for (int i = 0; i < Count; i++) {
            NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@"Item" action:actions[i] keyEquivalent:@"s"];
            [item setTarget:target];
            [item setKeyEquivalentModifierMask:masks[i]];
            [menu addItem:item];
        }
        [top setSubmenu:menu];
        [bar addItem:top];
        [NSApp setMainMenu:bar];

        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 300, 200)
                                                       styleMask:NSWindowStyleMaskTitled
                                                         backing:NSBackingStoreBuffered
                                                           defer:NO];
        [window setTitle:@"menu-key-equivalents"];
        [window makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];

        NSMutableArray *events = [NSMutableArray array];
        [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                              handler:^NSEvent *(NSEvent *event) {
                                                  [events addObject:event];
                                                  return event;
                                              }];
        [NSApp finishLaunching];
        BOOL ready = NO;
        NSDate *end = [NSDate dateWithTimeIntervalSinceNow:30];
        while ([end timeIntervalSinceNow] > 0 && [events count] < 5) {
            NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                untilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]
                                                   inMode:NSDefaultRunLoopMode
                                                  dequeue:YES];
            if (event != nil)
                [NSApp sendEvent:event];
            if (!ready && [window isKeyWindow]) {
                ready = YES;
                printf("READY\n");
            }
        }

        expect([events count] == 5, [NSString stringWithFormat:@"five key events arrived (%lu)", (unsigned long) [events count]]);
        if ([events count] == 5) {
            // typed in the order: Control-Command-S, Command-S, Option-Command-S, Control-S, Shift-Command-S
            NSEventModifierFlags relevant = NSEventModifierFlagControl | NSEventModifierFlagCommand | NSEventModifierFlagOption
                                            | NSEventModifierFlagShift;
            NSEventModifierFlags expected[5] = { masks[0], masks[1], masks[2], NSEventModifierFlagControl,
                                                 NSEventModifierFlagCommand | NSEventModifierFlagShift };
            for (int i = 0; i < 5; i++) {
                NSEvent *event = [events objectAtIndex:i];
                NSString *plain = [[event charactersIgnoringModifiers] lowercaseString];
                expect(([event modifierFlags] & relevant) == expected[i] && [plain isEqualToString:@"s"],
                       [NSString stringWithFormat:@"key %d has flags %lx and unmodified character \"%@\"", i,
                                                  (unsigned long) ([event modifierFlags] & relevant), plain]);
            }
        }
        expect(hits[ControlCommand] == 1, [NSString stringWithFormat:@"Control-Command-S runs its item once (%d)", hits[ControlCommand]]);
        expect(hits[Command] == 1, [NSString stringWithFormat:@"Command-S runs its item once (%d)", hits[Command]]);
        expect(hits[OptionCommand] == 1, [NSString stringWithFormat:@"Option-Command-S runs its item once (%d)", hits[OptionCommand]]);
        [window close];
    }
    return failures != 0;
}
