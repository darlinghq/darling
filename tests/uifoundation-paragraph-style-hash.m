// CFLAGS: -framework AppKit
// Guest test: equal NSParagraphStyle objects hash equal, so an equal style is found in a set. The class
// overrode isEqual: without hash, so two equal styles had different (identity) hashes and an equal style was
// not found in an NSSet or used as a dictionary key. Styles that differ only in horizontalAlignment are not
// equal, and 0.0 and -0.0 indents are equal and hash equal.
//
// Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wobjc-method-access"

// Not in the public headers; declared here so the test does not depend on the AppKit header it builds against.
@interface NSMutableParagraphStyle (TestSPI)
- (NSInteger) horizontalAlignment;
- (void) setHorizontalAlignment: (NSInteger) alignment;
@end

static int failures;
static void expect(BOOL ok, const char *name)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        NSMutableParagraphStyle *a = [[[NSMutableParagraphStyle alloc] init] autorelease];
        NSMutableParagraphStyle *b = [[a mutableCopy] autorelease];
        expect([a isEqual: b], "a copy is equal");
        expect([a hash] == [b hash], "equal styles hash equal");
        expect([[NSSet setWithObject: a] containsObject: b], "an equal style is found in a set");

        [b setAlignment: NSTextAlignmentCenter];
        expect(![a isEqual: b], "different alignment is not equal");

        [b setAlignment: [a alignment]];
        [b setHorizontalAlignment: [a horizontalAlignment] + 1];
        expect(![a isEqual: b], "different horizontalAlignment is not equal");
        [b setHorizontalAlignment: [a horizontalAlignment]];
        expect([a isEqual: b] && [a hash] == [b hash], "equal again once the alignments match");

        [a setHeadIndent: 0.0];
        [b setHeadIndent: -0.0];
        expect([a isEqual: b] && [a hash] == [b hash], "0.0 and -0.0 indents are equal and hash equal");
    }
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
