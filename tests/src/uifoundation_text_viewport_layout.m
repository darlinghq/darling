// NSTextViewportLayoutController (public TextKit 2 API, macOS 12) reports the layout fragments that intersect a viewport and
// lays out nothing past it: layoutViewport calls the delegate's willLayout, configureRenderingSurface for each visible
// fragment in order, and didLayout, and sets viewportRange; relocateViewportToTextLocation: and
// adjustViewportByVerticalOffset: move the viewport. A long file in a source editor depends on it. Before this test the
// class did not exist.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.05; }

@interface Viewport : NSObject <NSTextViewportLayoutControllerDelegate> {
@public
    CGRect bounds;
    NSTextContentStorage *storage;
    NSMutableArray *events; // "will", "fragment:<start offset>", "did"
}
@end
@implementation Viewport
- (CGRect)viewportBoundsForTextViewportLayoutController:(NSTextViewportLayoutController *)controller { return bounds; }
- (void)textViewportLayoutController:(NSTextViewportLayoutController *)controller
    configureRenderingSurfaceForTextLayoutFragment:(NSTextLayoutFragment *)fragment
{
    [events addObject:[NSString stringWithFormat:@"fragment:%lu", (unsigned long)testOffset(storage, [[fragment rangeInElement] location])]];
}
- (void)textViewportLayoutControllerWillLayout:(NSTextViewportLayoutController *)controller { [events addObject:@"will"]; }
- (void)textViewportLayoutControllerDidLayout:(NSTextViewportLayoutController *)controller { [events addObject:@"did"]; }
@end

// A delegate that implements only the required methods.
@interface MinimalViewport : NSObject <NSTextViewportLayoutControllerDelegate> {
@public
    int configured;
}
@end
@implementation MinimalViewport
- (CGRect)viewportBoundsForTextViewportLayoutController:(NSTextViewportLayoutController *)controller { return CGRectMake(0, 0, 100, 1000); }
- (void)textViewportLayoutController:(NSTextViewportLayoutController *)controller
    configureRenderingSurfaceForTextLayoutFragment:(NSTextLayoutFragment *)fragment { configured++; }
@end

int main(void)
{
    @autoreleasepool {
        NSFont *font = [NSFont userFixedPitchFontOfSize:14];
        CGFloat lh = CTFontGetAscent((CTFontRef)font) + CTFontGetDescent((CTFontRef)font) + CTFontGetLeading((CTFontRef)font);
        NSMutableString *text = [NSMutableString string];
        for (int i = 0; i < 100; i++) [text appendFormat:@"line %02d\n", i];
        // "line NN\n" is 8 characters.
        NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
        [storage setAttributedString:[[[NSAttributedString alloc] initWithString:text attributes:@{ NSFontAttributeName: font }] autorelease]];
        NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
        [storage addTextLayoutManager:manager];
        [manager setTextContainer:[[[NSTextContainer alloc] initWithSize:NSMakeSize(400, 1e6)] autorelease]];

        // The validator counts the fragments the layout makes.
        __block int laidOut = 0;
        [manager setRenderingAttributesValidator:^(NSTextLayoutManager *m, NSTextLayoutFragment *f) { laidOut++; }];

        NSTextViewportLayoutController *controller = [manager textViewportLayoutController];
        expect(controller != nil && [manager textViewportLayoutController] == controller && [controller textLayoutManager] == manager,
               "the layout manager has one viewport layout controller");
        expect([controller viewportRange] == nil, "there is no viewport range before a layout");
        Viewport *delegate = [[[Viewport alloc] init] autorelease];
        delegate->storage = storage;
        delegate->events = [NSMutableArray array];
        delegate->bounds = CGRectMake(0, 5.5 * lh, 400, 3.4 * lh);
        [controller setDelegate:delegate];
        expect([controller delegate] == delegate, "the delegate is set");
        expect(near([controller viewportBounds].origin.y, 5.5 * lh), "the viewport bounds are the delegate's");

        [controller layoutViewport];
        expect([delegate->events isEqual:(@[ @"will", @"fragment:40", @"fragment:48", @"fragment:56", @"fragment:64", @"did" ])],
               "the delegate sees will, the four visible lines in order, then did");
        NSTextRange *range = [controller viewportRange];
        expect(range != nil && testOffset(storage, [range location]) == 40 && testOffset(storage, [range endLocation]) == 72,
               "the viewport range covers the visible lines");
        expect(laidOut == 10, "only the lines up to the end of the viewport were laid out (ten fragments, not a hundred)");

        // Relocation moves the viewport to the fragment and reports the move.
        delegate->bounds = CGRectMake(0, 0, 400, 3.4 * lh);
        id<NSTextLocation> line50 = [storage locationFromLocation:[[storage documentRange] location] withOffset:400];
        CGFloat moved = [controller relocateViewportToTextLocation:line50];
        expect(near(moved, 50 * lh), "relocation reports how far the viewport top moved");
        expect(near([controller viewportBounds].origin.y, 50 * lh), "the viewport top is the fragment's top");
        [delegate->events removeAllObjects];
        [controller layoutViewport];
        expect([delegate->events isEqual:(@[ @"will", @"fragment:400", @"fragment:408", @"fragment:416", @"fragment:424", @"did" ])],
               "the next layout reports the lines from the location");
        expect(laidOut == 55, "the fragments up to the new viewport were laid out, and no others");
        // The client scrolls by what relocation returned: the viewport stays where it is, it does not move twice.
        delegate->bounds.origin.y = moved;
        expect(near([controller viewportBounds].origin.y, 50 * lh), "after the client scrolled by the returned offset the viewport is still there");
        [delegate->events removeAllObjects];
        [controller layoutViewport];
        expect([[delegate->events objectAtIndex:1] isEqual:@"fragment:400"], "and the same lines are laid out");

        // Adjusting by an offset.
        [controller adjustViewportByVerticalOffset:1.5 * lh];
        expect(near([controller viewportBounds].origin.y, 51.5 * lh), "adjusting moves the viewport down");
        [delegate->events removeAllObjects];
        [controller layoutViewport];
        expect([[delegate->events objectAtIndex:1] isEqual:@"fragment:408"], "the layout starts at the line the viewport is in");
        [controller adjustViewportByVerticalOffset:-52.5 * lh];
        [delegate->events removeAllObjects];
        [controller layoutViewport];
        expect([delegate->events isEqual:(@[ @"will", @"fragment:0", @"fragment:8", @"fragment:16", @"did" ])],
               "a viewport that starts above the text starts at its first line");

        // Past the end nothing is reported.
        [controller adjustViewportByVerticalOffset:200 * lh];
        [delegate->events removeAllObjects];
        [controller layoutViewport];
        expect([delegate->events isEqual:(@[ @"will", @"did" ])] && [controller viewportRange] == nil, "a viewport below the text reports no fragment");

        // A delegate with only the required methods works; an empty text has its one empty line.
        NSTextContentStorage *emptyStorage = [[[NSTextContentStorage alloc] init] autorelease];
        NSTextLayoutManager *emptyManager = [[[NSTextLayoutManager alloc] init] autorelease];
        [emptyStorage addTextLayoutManager:emptyManager];
        [emptyManager setTextContainer:[[[NSTextContainer alloc] initWithSize:NSMakeSize(400, 1e6)] autorelease]];
        MinimalViewport *minimal = [[[MinimalViewport alloc] init] autorelease];
        NSTextViewportLayoutController *emptyController = [emptyManager textViewportLayoutController];
        [emptyController setDelegate:minimal];
        [emptyController layoutViewport];
        expect(minimal->configured == 1, "an empty text shows its empty line");
        NSTextViewportLayoutController *standalone = [[[NSTextViewportLayoutController alloc] initWithTextLayoutManager:manager] autorelease];
        expect([standalone textLayoutManager] == manager, "a controller can be made for a layout manager");
    }
    return failures ? 1 : 0;
}
