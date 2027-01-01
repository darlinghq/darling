// CFLAGS: -framework Cocoa
// A slider whose value is bound on the control and on its cell to the same key of the same object writes that object
// once for one change, as macOS 26.7.3 does (hosted run 53091982784); bound to two keys, once each.
// The change is a step of tracking the mouse on the cell, which Darling writes back from the cell's value. macOS
// writes nothing for a value that the program set.
// The same for a checkbox. Where the control's binder does not observe the control (a text field's), the cell's
// binder keeps writing.
#import <Cocoa/Cocoa.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

@interface SBModel : NSObject {
@public
    double value, other;
    double least;
    int valueWrites, otherWrites;
}
- (double)value;
- (void)setValue:(double)number;
- (double)other;
- (void)setOther:(double)number;
@end

@implementation SBModel
- (double)value { return value; }
- (double)other { return other; }
- (void)setValue:(double)number
{
    valueWrites++;
    value = number < least ? least : number;
}
- (void)setOther:(double)number
{
    otherWrites++;
    other = number;
}
@end

// Both bound to "value".
static void bindBoth(NSControl *control, SBModel *model)
{
    [control bind: NSValueBinding toObject: model withKeyPath: @"value" options: nil];
    [[control cell] bind: NSValueBinding toObject: model withKeyPath: @"value" options: nil];
    model->valueWrites = 0;
}

static void unbindBoth(NSControl *control)
{
    [control unbind: NSValueBinding];
    [[control cell] unbind: NSValueBinding];
}

// control and cell: the key each is bound to, nil for none. One step of tracking, at the left end of the slider.
static SBModel *track(NSString *control, NSString *cell, double least)
{
    SBModel *model = [[[SBModel alloc] init] autorelease];
    model->value = model->other = 50;
    model->least = least;
    NSSlider *slider = [[[NSSlider alloc] initWithFrame: NSMakeRect(0, 0, 200, 24)] autorelease];
    [slider setMinValue: 0];
    [slider setMaxValue: 100];
    if (control != nil)
        [slider bind: NSValueBinding toObject: model withKeyPath: control options: nil];
    if (cell != nil)
        [[slider cell] bind: NSValueBinding toObject: model withKeyPath: cell options: nil];
    model->valueWrites = model->otherWrites = 0;
    [[slider cell] continueTracking: NSMakePoint(-10, 12) at: NSMakePoint(-10, 12) inView: slider];
    [slider unbind: NSValueBinding];
    [[slider cell] unbind: NSValueBinding];
    return model;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    [NSApplication sharedApplication];

    SBModel *model = track(@"value", nil, 0);
    expect(model->valueWrites == 1 && model->value == 0, @"bound on the control: one write");
    model = track(nil, @"value", 0);
    expect(model->valueWrites == 1 && model->value == 0, @"bound on the cell: one write");
    model = track(@"value", @"value", 0);
    expect(model->valueWrites == 1 && model->value == 0, @"bound on both: one write");
    model = track(@"value", @"other", 0);
    expect(model->valueWrites == 1 && model->otherWrites == 1 && model->value == 0 && model->other == 0,
        @"bound to two keys: one write each");
    // The setter takes another value than the one it is given: the write is not lost, and not repeated.
    model = track(@"value", @"value", 20);
    expect(model->valueWrites == 1 && model->value == 20, @"a setter that changes the value: one write, kept");

    model = [[[SBModel alloc] init] autorelease];
    NSTextField *field = [[[NSTextField alloc] initWithFrame: NSMakeRect(0, 0, 100, 24)] autorelease];
    bindBoth(field, model);
    [(NSCell *) [field cell] setObjectValue: @"7"];
    expect(model->value == 7, @"a text field bound on both: the cell's change is written");
    unbindBoth(field);

    model = [[[SBModel alloc] init] autorelease];
    NSButton *checkbox = [[[NSButton alloc] initWithFrame: NSMakeRect(0, 0, 100, 24)] autorelease];
    [checkbox setButtonType: NSSwitchButton];
    bindBoth(checkbox, model);
    [[checkbox cell] setNextState];
    expect(model->valueWrites == 1 && model->value == 1, @"a checkbox bound on both: one write");
    unbindBoth(checkbox);

    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
