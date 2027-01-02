// CFLAGS: -framework Cocoa
// A color panel set to no color leaves what its color picker shows as it was: there are no components to show. Without
// the check the picker writes its sliders from values that nothing set.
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

static void collect(NSView *view, NSMutableArray *sliders)
{
    if ([view isKindOfClass: [NSSlider class]])
        [sliders addObject: view];
    for (NSView *child in [view subviews])
        collect(child, sliders);
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    [NSApplication sharedApplication];
    NSColorPanel *panel = [NSColorPanel sharedColorPanel];
    [panel setColor: [NSColor colorWithCalibratedRed: 1 green: 0 blue: 0 alpha: 1]];

    NSMutableArray *sliders = [NSMutableArray array];
    collect([panel contentView], sliders);
    // the picker's and the one for opacity
    expect([sliders count] >= 2, @"the panel's sliders");
    for (NSSlider *slider in sliders) {
        [slider setMinValue: 0];
        [slider setMaxValue: 100];
        [slider setDoubleValue: 42];
    }

    [panel setColor: nil];

    // The opacity slider is the panel's own and shows an opacity of zero for no color.
    int kept = 0, zero = 0;
    for (NSSlider *slider in sliders) {
        if ([slider doubleValue] == 42)
            kept++;
        else if ([slider doubleValue] == 0)
            zero++;
    }
    expect(kept == (int) [sliders count] - 1 && zero == 1, @"no color: the picker's sliders are left as they were");

    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
