// A TextKit 2 layout manager can work for a text view's own TextKit 1 layout manager and container (UIFoundation private
// SPI used by NSTextView): it uses them, and leaves them where they are. Making it, adding it to a content storage, replacing
// its container, removing it and freeing it must not detach the layout manager from the text storage, take the container from
// the layout manager or add containers to it. Before the SPI, the layout manager made its own layout manager and took the
// container for it.
#import "uifoundation_textkit2.h"
#include <stdio.h>

@interface NSTextLayoutManager (TestAdoption)
- (void)_adoptLayoutManager:(NSLayoutManager *)layoutManager textContainer:(NSTextContainer *)container;
@end

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

int main(void)
{
    @autoreleasepool {
        NSTextStorage *storage = [[[NSTextStorage alloc] initWithString:@"hello\nworld"] autorelease];
        NSLayoutManager *viewLayoutManager = [[[NSLayoutManager alloc] init] autorelease];
        NSTextContainer *viewContainer = [[[NSTextContainer alloc] initWithContainerSize:NSMakeSize(300, 1e6)] autorelease];
        [storage addLayoutManager:viewLayoutManager];
        [viewLayoutManager addTextContainer:viewContainer];

        NSTextLayoutManager *layout = [[NSTextLayoutManager alloc] init];
        NSTextContentStorage *content = [[NSTextContentStorage alloc] init];
        [layout _adoptLayoutManager:viewLayoutManager textContainer:viewContainer];
        [content setTextStorage:storage];
        [content addTextLayoutManager:layout];
        expect([layout textContainer] == viewContainer, "the layout manager works on the container it was given");
        expect([viewContainer layoutManager] == viewLayoutManager && [[viewLayoutManager textContainers] count] == 1,
               "the container stays with the layout manager it was in");
        expect([viewLayoutManager textStorage] == storage && [[storage layoutManagers] count] == 1, "the layout manager stays on the storage");

        __block int fragments = 0;
        [layout enumerateTextLayoutFragmentsFromLocation:nil options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) { fragments++; return YES; }];
        expect(fragments == 2, "it lays the storage out in fragments");

        NSTextContainer *other = [[[NSTextContainer alloc] initWithContainerSize:NSMakeSize(100, 1e6)] autorelease];
        [layout setTextContainer:other];
        expect([layout textContainer] == other && [viewContainer layoutManager] == viewLayoutManager && [other layoutManager] == nil &&
               [[viewLayoutManager textContainers] count] == 1, "replacing the container touches no TextKit 1 object");
        [layout setTextContainer:viewContainer];

        [content removeTextLayoutManager:layout];
        expect([viewLayoutManager textStorage] == storage && [[storage layoutManagers] count] == 1, "removal leaves the layout manager on the storage");
        [content addTextLayoutManager:layout];
        [layout release];
        [content release];
        expect([viewLayoutManager textStorage] == storage && [[storage layoutManagers] count] == 1 &&
               [viewContainer layoutManager] == viewLayoutManager && [[viewLayoutManager textContainers] count] == 1,
               "freeing both leaves the view's objects as they were");
    }
    return failures ? 1 : 0;
}
