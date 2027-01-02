// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The markup commands of AnnotationKit's highlight control: highlight, underline and strikethrough of the words selected in
// a PDFView. With a PDFKit that cannot add annotations they must say that nothing was marked; the last line tells which
// of the two was checked.
#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>
#import <objc/message.h>
#import "pdfkit_text_helpers.h"

static BOOL canAnnotate;

static NSUInteger countOf(PDFPage *page, NSString *type)
{
    NSUInteger count = 0;
    if (canAnnotate) {
        for (id annotation in [page performSelector:NSSelectorFromString(@"annotations")])
            if ([[annotation performSelector:@selector(type)] isEqual:type])
                count++;
    }
    return count;
}

static void send(id control)
{
    [NSApp sendAction:[control action] to:[control target] from:control];
}

// Stands for the PDF view, and for its document: counts how often the controller asks for the selection. With it the
// clicks are checked even where no annotation can be added.
@interface FakeView : NSObject
{
@public
    id _controller;
    int _asked;
}
@end

@implementation FakeView
- (id)document { return self; }
- (id)akController { return _controller; }
- (id)currentSelection { _asked++; return nil; }
@end

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        SEL enable = NSSelectorFromString(@"EnableAnnotationKit");
        if (![PDFView respondsToSelector:enable]) {
            printf("FAIL: PDFKit has no annotation controller\n");
            return 1;
        }
        [PDFView performSelector:enable];
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 400, 500)
            styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO];
        PDFView *view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 400, 500)] autorelease];
        [[window contentView] addSubview:view];
        PDFDocument *document = documentOf([PDFDocument class], [NSArray arrayWithObject:
            @"BT /F1 10 Tf 10 50 Td (abc abc) Tj 0 -20 Td (xyz) Tj ET"], @"");
        [view setDocument:document];
        PDFPage *page = [document pageAtIndex:0];
        id controller = [document performSelector:NSSelectorFromString(@"akController")];
        SEL mark = NSSelectorFromString(@"_darlingMarkSelection:");
        if (![controller respondsToSelector:mark]) {
            printf("FAIL: the controller cannot mark a selection\n");
            return 1;
        }
        canAnnotate = [page respondsToSelector:NSSelectorFromString(@"addAnnotation:")];

        NSView *item = ((id (*)(id, SEL, NSUInteger, NSUInteger))objc_msgSend)(controller,
            NSSelectorFromString(@"toolbarButtonItemOfType:style:"), 12, 0);
        NSSegmentedControl *control = [[item subviews] lastObject];
        NSMenu *menu = [control menuForSegment:1];
        CHECK([menu numberOfItems] == 3);

        // nothing selected: nothing marked
        CHECK(!((BOOL (*)(id, SEL, id))objc_msgSend)(controller, mark, @"/Highlight"));

        // both lines, with the first segment
        PDFSelection *both = [page selectionForRange:NSMakeRange(0, [page numberOfCharacters])];
        CHECK([[both selectionsByLine] count] == 2);
        [view setCurrentSelection:both];
        [control setSelectedSegment:0];
        send(control);
        CHECK(countOf(page, @"Highlight") == (canAnnotate ? 2 : 0));
        // the selection stays when nothing was marked
        CHECK(([view currentSelection] == nil) == canAnnotate);
        // a selection with no way to mark it is not reported as marked
        if (!canAnnotate)
            CHECK(!((BOOL (*)(id, SEL, id))objc_msgSend)(controller, mark, @"/Highlight"));

        // the second segment only opens the menu
        [view setCurrentSelection:[page selectionForRange:NSMakeRange(0, 3)]];
        [control setSelectedSegment:1];
        send(control);
        CHECK(countOf(page, @"Highlight") == (canAnnotate ? 2 : 0));
        CHECK([view currentSelection] != nil);

        if ([menu numberOfItems] == 3) {
            send([menu itemAtIndex:1]);
            CHECK(countOf(page, @"Underline") == (canAnnotate ? 1 : 0));
            [view setCurrentSelection:[page selectionForRange:NSMakeRange(0, 3)]];
            send([menu itemAtIndex:2]);
            CHECK(countOf(page, @"StrikeOut") == (canAnnotate ? 1 : 0));
        }

        // another document in the view: its selection is not marked by the first document's controls
        PDFDocument *other = documentOf([PDFDocument class], [NSArray arrayWithObject:
            @"BT /F1 10 Tf 10 50 Td (abc) Tj ET"], @"");
        [view setDocument:other];
        PDFPage *otherPage = [other pageAtIndex:0];
        [view setCurrentSelection:[otherPage selectionForRange:NSMakeRange(0, 3)]];
        [control setSelectedSegment:0];
        send(control);
        CHECK(countOf(otherPage, @"Highlight") == 0);
        CHECK([view currentSelection] != nil);

        // which clicks ask for the selection
        FakeView *fake = [[[FakeView alloc] init] autorelease];
        fake->_controller = controller;
        [controller performSelector:NSSelectorFromString(@"_darlingSetPDFView:") withObject:fake];
        [control setSelectedSegment:0];
        send(control);
        CHECK(fake->_asked == 1);
        [control setSelectedSegment:1];
        send(control);
        CHECK(fake->_asked == 1);
        if ([menu numberOfItems] == 3) {
            send([menu itemAtIndex:0]);
            send([menu itemAtIndex:1]);
            send([menu itemAtIndex:2]);
            CHECK(fake->_asked == 4);
        }
        fake->_controller = nil;
        [control setSelectedSegment:0];
        send(control);
        CHECK(fake->_asked == 4);
        [window release];
    }
    if (failures) {
        printf("FAIL: %d checks\n", failures);
        return 1;
    }
    printf("PASS: annotationkit_markup (%s)\n", canAnnotate ? "annotations made" : "PDFKit cannot add annotations");
    return 0;
}
