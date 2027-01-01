// CFLAGS: -framework Cocoa
// Activating a color well gives the color panel the well's color and sends no action; the action follows a change of
// the panel's color, and the panel announces a change only for another color. macOS 26.7.3 (hosted run 53091982784).
#import <Cocoa/Cocoa.h>
#include <stdio.h>

static int failures, actions, notes;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

@interface CWTarget : NSObject
@end

@implementation CWTarget
- (void)act:(id)sender { actions++; }
- (void)note:(NSNotification *)notification { notes++; }
@end

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    [NSApplication sharedApplication];
    CWTarget *target = [[[CWTarget alloc] init] autorelease];
    NSColor *blue = [NSColor colorWithCalibratedRed: 0 green: 0 blue: 1 alpha: 1];
    NSColor *red = [NSColor colorWithCalibratedRed: 1 green: 0 blue: 0 alpha: 1];
    NSColor *green = [NSColor colorWithCalibratedRed: 0 green: 1 blue: 0 alpha: 1];
    NSColorPanel *panel = [NSColorPanel sharedColorPanel];
    NSColorWell *well = [[[NSColorWell alloc] initWithFrame: NSMakeRect(0, 0, 60, 40)] autorelease];
    [well setColor: blue];
    [well setTarget: target];
    [well setAction: @selector(act:)];
    [panel setColor: red];
    [[NSNotificationCenter defaultCenter] addObserver: target selector: @selector(note:)
        name: NSColorPanelColorDidChangeNotification object: panel];

    actions = notes = 0;
    [well activate: YES];
    expect(actions == 0, @"activation: no action");
    expect(notes == 1 && [[panel color] isEqual: blue] && [[well color] isEqual: blue],
        @"activation: the panel gets the color once");

    actions = notes = 0;
    [panel setColor: green];
    expect(actions == 1 && notes == 1 && [[well color] isEqual: green], @"another color in the panel: one action");

    actions = notes = 0;
    [panel setColor: green];
    expect(actions == 0 && notes == 0, @"the same color in the panel: nothing");

    actions = notes = 0;
    [well setColor: red];
    expect(actions == 0 && notes == 1 && [[panel color] isEqual: red], @"the well's own color: the panel follows");

    [well deactivate];
    actions = notes = 0;
    [panel setColor: green];
    expect(actions == 0 && [[well color] isEqual: red], @"deactivated: the panel changes nothing");

    [well setColor: green];
    actions = notes = 0;
    [well activate: YES];
    expect(actions == 0 && notes == 0, @"activation with the panel's color: nothing announced");
    [well deactivate];

    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
