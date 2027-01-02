// CFLAGS: -framework Cocoa
// Activating a color well gives the color panel the well's color and sends no action; the action follows a change of
// the panel's color, and the panel announces a change only for another color. macOS 26.7.3 (hosted run 53091982784).
#import <Cocoa/Cocoa.h>
#include <stdio.h>

static int failures, actions, notes;
static id lastSender;
static int senderActions;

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
- (void)act:(id)sender
{
    actions++;
    if (sender == lastSender)
        senderActions++;
}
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

    // What a click does after activating: it gives the panel the well's color again.
    actions = notes = 0;
    [panel setColor: [well color]];
    expect(actions == 0 && notes == 0, @"click: nothing more");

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

    // A second well, both without exclusive use of the panel.
    NSColorWell *second = [[[NSColorWell alloc] initWithFrame: NSMakeRect(0, 0, 60, 40)] autorelease];
    [second setColor: blue];
    [second setTarget: target];
    [second setAction: @selector(act:)];
    [well activate: NO];
    lastSender = second;
    senderActions = 0;
    [second activate: NO];
    expect(senderActions == 0, @"second well: no action on activating it");
    actions = 0;
    [panel setColor: red];
    expect(actions == 2 && [[well color] isEqual: red] && [[second color] isEqual: red], @"second well: a pick reaches both");
    [well deactivate];
    [second deactivate];

    // No color is a color too: announced once.
    notes = 0;
    [panel setColor: nil];
    expect(notes == 1, @"no color: announced");
    notes = 0;
    [panel setColor: nil];
    expect(notes == 0, @"no color again: nothing");

    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
