// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest regression test for PDFOutline, the PDFAction classes and -[PDFView performAction:]:
// the table of contents of files made here, sound and broken, and a tree built by hand.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <sys/resource.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSString *g_pageTree = @"<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 3 >>";

// Object 1 is the catalog, 2 the page tree, 3 to 5 the pages; the others follow from 6.
static PDFDocument *documentWithTrailer(NSString *catalog, NSArray *others, NSString *trailerExtra)
{
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:
        [NSString stringWithFormat:@"<< /Type /Catalog /Pages 2 0 R %@ >>", catalog],
        g_pageTree,
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] >>",
        nil];
    [objects addObjectsFromArray:others];

    NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
    NSMutableString *table = [NSMutableString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n",
        (unsigned long)([objects count] + 1)];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [table appendFormat:@"%010lu 00000 n \n", (unsigned long)[data length]];
        [data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n",
            (unsigned long)(i + 1), [objects objectAtIndex:i]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSUInteger xref = [data length];
    [data appendData:[[NSString stringWithFormat:@"%@trailer\n<< /Size %lu /Root 1 0 R %@ >>\nstartxref\n%lu\n%%%%EOF\n",
        table, (unsigned long)([objects count] + 1), trailerExtra, (unsigned long)xref]
        dataUsingEncoding:NSASCIIStringEncoding]];
    return [[[PDFDocument alloc] initWithData:data] autorelease];
}

static PDFDocument *document(NSString *catalog, NSArray *others)
{
    return documentWithTrailer(catalog, others, @"");
}

static void checkDestination(PDFDocument *doc, PDFDestination *destination, NSUInteger page, CGFloat x, CGFloat y)
{
    CHECK(destination != nil);
    CHECK([doc indexForPage:[destination page]] == page);
    CHECK([destination point].x == x);
    CHECK([destination point].y == y);
}

static void testReading(void)
{
    const CGFloat none = kPDFDestinationUnspecifiedValue;
    PDFDocument *doc = document(@"/Outlines 6 0 R /Names << /Dests 16 0 R >> /Dests 18 0 R", [NSArray arrayWithObjects:
        @"<< /Type /Outlines /First 7 0 R /Last 15 0 R >>",                                   // 6
        @"<< /Title (One) /Parent 6 0 R /Next 10 0 R /First 8 0 R /Count 2 /Dest [3 0 R /XYZ 10 20 0] >>",
        @"<< /Title (One.a) /Parent 7 0 R /Next 9 0 R /A << /S /GoTo /D (deep) >> >>",        // 8
        @"<< /Title <FEFF00DC006E> /Parent 7 0 R /Dest /old >>",
        @"<< /Title (Web) /Next 11 0 R /A << /S /URI /URI (https://example.org/a?b=1) >> >>", // 10
        @"<< /Title (Next) /Next 12 0 R /A << /S /Named /N /PrevPage >> >>",
        @"<< /Title (FitH) /Next 13 0 R /Count -1 /First 14 0 R /Dest [4 0 R /FitH 250] >>",  // 12
        @"<< /Title (Fit) /Next 15 0 R /Dest [5 0 R /Fit] >>",
        @"<< /Title (hidden) /Parent 12 0 R /Dest [3 0 R /FitV 30] >>",                       // 14
        @"<< /Title (FitR) /Dest [3 0 R /FitR 1 2 3 4] >>",
        @"<< /Kids [17 0 R] >>",                                                              // 16
        @"<< /Names [(deep) << /D [4 0 R /XYZ null 40 null] >>] >>",
        @"<< /old [5 0 R /XYZ 5 6 1] >>",                                                     // 18
        nil]);
    PDFOutline *root = [doc outlineRoot];
    CHECK(root != nil && [doc outlineRoot] == root);
    CHECK([root document] == doc && [root parent] == nil && [root index] == 0);
    CHECK([root numberOfChildren] == 6);
    BOOL raised = NO;
    @try {
        [root childAtIndex:6];
    } @catch (NSException *exception) {
        raised = [[exception name] isEqualToString:NSRangeException];
    }
    CHECK(raised && [root isOpen]);

    PDFOutline *one = [root childAtIndex:0];
    CHECK([[one label] isEqualToString:@"One"] && [one isOpen]);
    CHECK([one parent] == root && [one document] == doc && [one index] == 0);
    CHECK([one numberOfChildren] == 2);
    CHECK([[one action] isKindOfClass:[PDFActionGoTo class]] && [[[one action] type] isEqualToString:@"GoTo"]);
    checkDestination(doc, [one destination], 0, 10, 20);

    PDFOutline *named = [one childAtIndex:0];
    CHECK([named parent] == one && [named index] == 0 && [named document] == doc);
    checkDestination(doc, [named destination], 1, none, 40);
    PDFOutline *old = [one childAtIndex:1];
    CHECK([[old label] isEqualToString:@"\u00DCn"] && [old index] == 1 && ![old isOpen]);
    checkDestination(doc, [old destination], 2, 5, 6);

    PDFActionURL *web = (PDFActionURL *)[[root childAtIndex:1] action];
    CHECK([web isKindOfClass:[PDFActionURL class]] && [[web type] isEqualToString:@"URI"]);
    CHECK([[[web URL] absoluteString] isEqualToString:@"https://example.org/a?b=1"]);
    CHECK([[root childAtIndex:1] destination] == nil);

    PDFActionNamed *previous = (PDFActionNamed *)[[root childAtIndex:2] action];
    CHECK([previous isKindOfClass:[PDFActionNamed class]] && [previous name] == kPDFActionNamedPreviousPage);

    PDFOutline *fitH = [root childAtIndex:3];
    CHECK(![fitH isOpen] && [fitH numberOfChildren] == 1);
    checkDestination(doc, [fitH destination], 1, none, 250);
    checkDestination(doc, [[fitH childAtIndex:0] destination], 0, 30, none);
    checkDestination(doc, [[root childAtIndex:4] destination], 2, none, none);
    checkDestination(doc, [[root childAtIndex:5] destination], 0, 1, 4);
}

static NSUInteger g_pageLoads = 0;
static id countPageAtIndex(id self, SEL selector, NSUInteger index)
{
    g_pageLoads++;
    [NSException raise:NSInvalidArgumentException format:@"a page that cannot be made"];
    return nil;
}

// The outline while no page of the document can be made.
static PDFOutline *outlineWithoutPages(PDFDocument *doc)
{
    Method method = class_getInstanceMethod([PDFDocument class], @selector(pageAtIndex:));
    IMP pageAtIndex = method_setImplementation(method, (IMP)countPageAtIndex);
    g_pageLoads = 0;
    PDFOutline *root = [doc outlineRoot];
    method_setImplementation(method, pageAtIndex);
    return root;
}

static void testBroken(void)
{
    // /Next back to an earlier item, /First to an ancestor and to the outlines, an item its own /Next
    PDFDocument *doc = document(@"/Outlines 6 0 R", [NSArray arrayWithObjects:
        @"<< /First 7 0 R /Count 2000000000 >>",
        @"<< /Title (a) /Next 8 0 R /First 7 0 R /Parent 7 0 R /Count -2000000000 >>",
        @"<< /Title (b) /Next 7 0 R /First 9 0 R /Parent 9 0 R /Count 2000000000 >>",
        @"<< /Title (c) /Next 9 0 R /First 6 0 R >>",
        nil]);
    PDFOutline *root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 2);
    CHECK(![[root childAtIndex:0] isOpen] && [[root childAtIndex:0] numberOfChildren] == 0);
    CHECK([[root childAtIndex:1] isOpen] && [[root childAtIndex:1] numberOfChildren] == 1);
    CHECK([[[root childAtIndex:1] childAtIndex:0] numberOfChildren] == 0);

    // wrong types, missing pages and names, a name that names a name, a name tree with a loop
    doc = document(@"/Outlines 6 0 R /Names << /Dests 16 0 R >> /Dests 17 0 R", [NSArray arrayWithObjects:
        @"<< /First 7 0 R >>",
        @"<< /Title 12 /Count (x) /Dest 5 /Next 8 0 R >>",
        @"<< /Title (array action) /A [1 2] /Next 9 0 R >>",
        @"<< /Title (no page) /Dest [99 0 R /Fit] /Next 10 0 R /First (no) >>",
        @"<< /Title (not a page) /Dest [6 0 R /Fit] /Next 11 0 R >>",
        @"<< /Title (no name) /Dest (absent) /Next 12 0 R >>",
        @"<< /Title (name of a name) /Dest /round /Next 13 0 R >>",
        @"<< /Title (bad URI) /A << /S /URI /URI 7 >> /Next 14 0 R >>",
        @"<< /Title (unknown) /A << /S /Launch >> /Next 15 0 R >>",
        @"<< /Title (short) /A << /S /GoTo /D [3 0 R] >> /Next (none) >>",
        @"<< /Kids [16 0 R 99 0 R 5] /Names [(odd)] >>",
        @"<< /round /round >>",
        nil]);
    root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 9);
    CHECK([[root childAtIndex:0] label] == nil);
    // an array without a fit name is still a destination
    checkDestination(doc, [[root childAtIndex:8] destination], 0, kPDFDestinationUnspecifiedValue,
        kPDFDestinationUnspecifiedValue);
    [[root childAtIndex:8] removeFromParent];
    for (NSUInteger i = 0; i < [root numberOfChildren]; i++) {
        CHECK([[root childAtIndex:i] destination] == nil);
        CHECK([[root childAtIndex:i] action] == nil);
    }

    // a page number instead of a page, counted from 0
    doc = document(@"/Outlines 6 0 R", [NSArray arrayWithObjects:@"<< /First 7 0 R >>",
        @"<< /Dest [2 /XYZ 7 8 0] /Next 8 0 R >>",
        @"<< /Dest [3 /Fit] /Next 9 0 R >>",
        @"<< /Dest [-1 /Fit] >>", nil]);
    root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 3);
    checkDestination(doc, [[root childAtIndex:0] destination], 2, 7, 8);
    CHECK([[root childAtIndex:1] destination] == nil && [[root childAtIndex:2] destination] == nil);

    // An entry that is no page and a /Count that hides it: CGPDFDocumentGetPage gives object 5 as the
    // second page, so object 4, second in the tree, must not lead there.
    g_pageTree = @"<< /Type /Pages /Kids [6 0 R 5 0 R] /Count 2 >>";
    doc = document(@"/Outlines 7 0 R", [NSArray arrayWithObjects:
        @"<< /Type /Pages /Parent 2 0 R /Kids [3 0 R 42 4 0 R] /Count 1 >>",
        @"<< /First 8 0 R >>",
        @"<< /Dest [3 0 R /Fit] /Next 9 0 R >>",
        @"<< /Dest [4 0 R /Fit] >>", nil]);
    g_pageTree = @"<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 3 >>";
    root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 2);
    CHECK([doc indexForPage:[[[root childAtIndex:0] destination] page]] == 0);
    CHECK([[root childAtIndex:1] destination] == nil);

    // deeper than any real table of contents: cut off, not followed down
    NSMutableArray *items = [NSMutableArray arrayWithObject:@"<< /First 7 0 R >>"];
    for (int i = 0; i < 5000; i++)
        [items addObject:[NSString stringWithFormat:@"<< /Title (d) /First %d 0 R >>", 8 + i]];
    root = [document(@"/Outlines 6 0 R", items) outlineRoot];
    NSUInteger depth = 0;
    for (PDFOutline *item = root; [item numberOfChildren] > 0; item = [item childAtIndex:0])
        depth++;
    CHECK(depth == 64);

    // a long chain of siblings is all read
    items = [NSMutableArray arrayWithObject:@"<< /First 7 0 R >>"];
    for (int i = 0; i < 3000; i++)
        [items addObject:[NSString stringWithFormat:@"<< /Title (s) /Next %d 0 R >>", 8 + i]];
    CHECK([[document(@"/Outlines 6 0 R", items) outlineRoot] numberOfChildren] == 3000);

    // a null /Dest does not hide /A, and a page that cannot be made does not lose the outline
    root = outlineWithoutPages(document(@"/Outlines 6 0 R", [NSArray arrayWithObjects:@"<< /First 7 0 R >>",
        @"<< /Dest null /A << /S /Named /N /NextPage >> /Next 8 0 R >>",
        @"<< /Title (unmade) /Dest [3 0 R /Fit] >>", nil]));
    CHECK(g_pageLoads == 1);
    CHECK([root numberOfChildren] == 2);
    CHECK([[[root childAtIndex:0] action] isKindOfClass:[PDFActionNamed class]]);
    CHECK([[[root childAtIndex:1] label] isEqualToString:@"unmade"]);
    CHECK([[root childAtIndex:1] destination] == nil);

    CHECK(document(@"", [NSArray array]) != nil);
    CHECK([document(@"", [NSArray array]) outlineRoot] == nil);
    CHECK([document(@"/Outlines [1 2]", [NSArray array]) outlineRoot] == nil);
    CHECK([[[[PDFDocument alloc] init] autorelease] outlineRoot] == nil);

    // Standard security handler, revision 2, user password "secret"
    doc = documentWithTrailer(@"/Outlines 7 0 R", [NSArray arrayWithObjects:
        @"<< /Filter /Standard /V 1 /R 2 /P -4 "
            "/O <92FE0F4454AD4C9644693F33C07CB54F587DCE1E2682FE9ECEA6107A1EF630DD> "
            "/U <A2D98DD93474875EC95C60445C51FE1DF35FFAAC7DA1BACA629058B1C08A8E39> >>",
        @"<< /First 8 0 R >>",
        @"<< /Dest [3 0 R /Fit] >>",
        nil], @"/Encrypt 6 0 R /ID [<000102030405060708090A0B0C0D0E0F> <000102030405060708090A0B0C0D0E0F>]");
    CHECK([doc isLocked]);
    CHECK([doc outlineRoot] == nil);
    // Onyx2D may be unable to decrypt, and then the document stays locked
    if ([doc unlockWithPassword:@"secret"])
        CHECK([[doc outlineRoot] numberOfChildren] == 1);
    else
        CHECK([doc outlineRoot] == nil);
}

// A stream whose length is wrong. A reader may repair it, leave it out or raise for it.
static NSString *const g_broken = @"<< /Length 999999999 >>\nstream\n\nendstream";

static void testHostile(void)
{
    // A broken object as a destination, an action, a name tree node, below a page and as a /Next.
    // One for each: a reader that raises may do so only once. The page with /Kids is a plain page
    // to Onyx2D, so that only the walk of the outline reader comes to its object.
    g_pageTree = @"<< /Type /Pages /Kids [3 0 R 10 0 R 4 0 R 5 0 R] /Count 4 >>";
    PDFDocument *doc = document(@"/Outlines 6 0 R /Names << /Dests 12 0 R >>", [NSArray arrayWithObjects:
        @"<< /First 7 0 R >>",                                                 // 6
        @"<< /Title (dest) /Dest 9 0 R /Next 8 0 R >>",
        @"<< /Title (action) /A 15 0 R /Next 11 0 R >>",                        // 8
        g_broken,
        @"<< /Type /Page /Parent 2 0 R /Kids [17 0 R] >>",                     // 10
        @"<< /Title (read page) /Dest [3 0 R /Fit] /Next 13 0 R >>",
        @"<< /Names [(a) [3 0 R /Fit]] /Kids [16 0 R] >>",                     // 12
        @"<< /Title (read name) /Dest (a) /Next 14 0 R >>",
        @"<< /Title (unread page) /Dest [4 0 R /Fit] /Next 18 0 R >>",        // 14
        g_broken, g_broken, g_broken, g_broken,                                // 15 to 18
        nil]);
    g_pageTree = @"<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 3 >>";
    PDFOutline *root = nil;
    @try {
        root = [doc outlineRoot];
    } @catch (NSException *exception) {
        CHECK(!"outlineRoot raised");
    }
    CHECK([root numberOfChildren] == 5);
    if ([root numberOfChildren] == 5) {
        CHECK([[[root childAtIndex:0] label] isEqualToString:@"dest"] && [[root childAtIndex:0] action] == nil);
        CHECK([[[root childAtIndex:1] label] isEqualToString:@"action"] && [[root childAtIndex:1] action] == nil);
        CHECK([doc indexForPage:[[[root childAtIndex:2] destination] page]] == 0);
        CHECK([doc indexForPage:[[[root childAtIndex:3] destination] page]] == 0);
        CHECK([[root childAtIndex:4] destination] == nil);
    }

    // many name tree nodes that share one array: scanned once, else this takes minutes
    NSString *array = [NSString stringWithFormat:@"[%@]",
        [@"" stringByPaddingToLength:400000 withString:@"0 " startingAtIndex:0]];
    NSString *nodes = [@"" stringByPaddingToLength:20000 * 30 withString:@"<< /Names 9 0 R /Kids 9 0 R >>"
                                   startingAtIndex:0];
    doc = document(@"/Outlines 6 0 R /Names << /Dests 8 0 R >>", [NSArray arrayWithObjects:
        @"<< /First 7 0 R >>", @"<< /Dest (absent) >>",
        [NSString stringWithFormat:@"<< /Kids [%@] >>", nodes], array, nil]);
    NSDate *start = [NSDate date];
    CHECK([[doc outlineRoot] numberOfChildren] == 1);
    CHECK(-[start timeIntervalSinceNow] < 30);

    // items that share one title and one URI share what is made of them
    NSString *text = [@"" stringByPaddingToLength:1000 withString:@"a" startingAtIndex:0];
    doc = document(@"/Outlines 6 0 R", [NSArray arrayWithObjects:
        @"<< /First 7 0 R >>",
        @"<< /Title 9 0 R /A << /S /URI /URI 10 0 R >> /Next 8 0 R >>",
        @"<< /Title 9 0 R /A << /S /URI /URI 10 0 R >> >>",
        [NSString stringWithFormat:@"(%@)", text],
        [NSString stringWithFormat:@"(https://example.org/%@)", text], nil]);
    root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 2);
    PDFOutline *first = [root childAtIndex:0], *second = [root childAtIndex:1];
    CHECK([[first label] isEqualToString:text] && [first label] == [second label]);
    NSURL *url = [(PDFActionURL *)[first action] URL];
    CHECK(url != nil && url == [(PDFActionURL *)[second action] URL]);

    // a page that cannot be made is tried once, however many items lead there
    NSMutableArray *items = [NSMutableArray arrayWithObject:@"<< /First 7 0 R >>"];
    for (int i = 0; i < 100; i++)
        [items addObject:[NSString stringWithFormat:@"<< /Dest [3 0 R /Fit] /Next %d 0 R >>", 8 + i]];
    doc = document(@"/Outlines 6 0 R", items);
    CHECK([outlineWithoutPages(doc) numberOfChildren] == 100);
    CHECK(g_pageLoads == 1);
}

// Names resolve whatever their order and common beginnings, the first of a repeated one counts, and one
// longer than the reader takes is not looked up.
static void testNames(void)
{
    NSString *longName = [@"" stringByPaddingToLength:2000 withString:@"n" startingAtIndex:0];
    PDFDocument *doc = document(@"/Outlines 6 0 R /Names << /Dests 12 0 R >>", [NSArray arrayWithObjects:
        @"<< /First 7 0 R >>",                                                // 6
        @"<< /Dest (ab) /Next 8 0 R >>",
        @"<< /Dest (a) /Next 9 0 R >>",                                        // 8
        @"<< /Dest (abc) /Next 10 0 R >>",
        [NSString stringWithFormat:@"<< /Dest (%@) /Next 11 0 R >>", longName], // 10
        @"<< /Dest (b) >>",
        [NSString stringWithFormat:@"<< /Names [(b) [5 0 R /Fit] (abc) [4 0 R /Fit] (%@) [3 0 R /Fit] "
            @"(ab) [4 0 R /Fit] (a) [3 0 R /Fit] (ab) [5 0 R /Fit]] >>", longName], // 12
        nil]);
    PDFOutline *root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 5);
    if ([root numberOfChildren] != 5)
        return;
    CHECK([doc indexForPage:[[[root childAtIndex:0] destination] page]] == 1);
    CHECK([doc indexForPage:[[[root childAtIndex:1] destination] page]] == 0);
    CHECK([doc indexForPage:[[[root childAtIndex:2] destination] page]] == 1);
    CHECK([[root childAtIndex:3] destination] == nil);
    CHECK([doc indexForPage:[[[root childAtIndex:4] destination] page]] == 2);

    // malformed input is bounded
    doc = document([NSString stringWithFormat:@"/Outlines 6 0 R /Dests << /%@ [4 0 R /Fit] >>", longName],
        [NSArray arrayWithObjects:@"<< /First 7 0 R >>", [NSString stringWithFormat:@"<< /Dest /%@ >>", longName], nil]);
    root = [doc outlineRoot];
    CHECK([root numberOfChildren] == 1 && [[root childAtIndex:0] destination] == nil);
}

// A large table of contents is read whole: 10,000 items, each with a long title and an address of its own,
// and one that goes to a long name.
static void testLarge(void)
{
    const int count = 10000;
    NSString *title = [@"" stringByPaddingToLength:300 withString:@"t" startingAtIndex:0];
    NSString *name = [@"" stringByPaddingToLength:127 withString:@"d" startingAtIndex:0];
    NSMutableArray *objects = [NSMutableArray arrayWithObject:@"<< /First 7 0 R >>"];
    for (int i = 0; i < count; i++)
        [objects addObject:[NSString stringWithFormat:
            @"<< /Title (%@ %d) /A << /S /URI /URI (https://example.org/%@/%d) >> /Next %d 0 R >>",
            title, i, title, i, 8 + i]];
    [objects addObject:[NSString stringWithFormat:@"<< /Title (last) /Dest /%@ >>", name]];
    PDFDocument *doc = document([NSString stringWithFormat:@"/Outlines 6 0 R /Dests << /%@ [4 0 R /Fit] >>", name],
        objects);
    PDFOutline *root = [doc outlineRoot];
    CHECK([root numberOfChildren] == count + 1);
    if ([root numberOfChildren] != count + 1)
        return;
    PDFOutline *item = [root childAtIndex:count - 1];
    CHECK([[item label] length] == [title length] + 5 && [[item label] hasSuffix:@" 9999"]);
    CHECK([[[(PDFActionURL *)[item action] URL] absoluteString] hasSuffix:@"/9999"]);
    CHECK([doc indexForPage:[[[root childAtIndex:count] destination] page]] == 1);
}

@interface TestOutline : PDFOutline
@end
@implementation TestOutline
@end

static PDFOutline *makeOutline(NSString *label)
{
    PDFOutline *item = [[[TestOutline alloc] init] autorelease];
    [item setLabel:label];
    return item;
}

static void testTree(void)
{
    PDFDocument *doc = document(@"", [NSArray array]);
    PDFOutline *root = makeOutline(@"root");
    PDFOutline *a = makeOutline(@"a"), *b = makeOutline(@"b"), *c = makeOutline(@"c");
    [root insertChild:b atIndex:0];
    [root insertChild:a atIndex:0];
    [root insertChild:c atIndex:2];
    CHECK([root numberOfChildren] == 3 && [root childAtIndex:0] == a && [root childAtIndex:2] == c);
    CHECK([b index] == 1 && [b parent] == root && [b document] == nil);

    [doc setOutlineRoot:root];
    CHECK([doc outlineRoot] == root && [root document] == doc && [b document] == doc);

    [root insertChild:a atIndex:2]; // to the end of the same parent
    CHECK([root numberOfChildren] == 3 && [root childAtIndex:2] == a && [a index] == 2);
    [b insertChild:c atIndex:0];
    CHECK([root numberOfChildren] == 2 && [c parent] == b && [c document] == doc);

    [c insertChild:root atIndex:0]; // cycles
    [c insertChild:b atIndex:0];
    [b insertChild:b atIndex:0];
    CHECK([c numberOfChildren] == 0 && [root parent] == nil && [b parent] == root);

    BOOL raised = NO;
    @try {
        [root insertChild:makeOutline(@"d") atIndex:5];
    } @catch (NSException *exception) {
        raised = [[exception name] isEqualToString:NSRangeException];
    }
    CHECK(raised && [root numberOfChildren] == 2);

    [c removeFromParent];
    CHECK([b numberOfChildren] == 0 && [c parent] == nil && [c document] == nil && [c index] == 0);
    CHECK([[c label] isEqualToString:@"c"]);
    [c removeFromParent];
    [root removeFromParent];
    CHECK([doc outlineRoot] == root);

    NSMutableString *text = [NSMutableString stringWithString:@"one"];
    [c setLabel:text];
    [text appendString:@" two"];
    CHECK([[c label] isEqualToString:@"one"]);
    // closed without children, whatever was set
    [c setIsOpen:YES];
    CHECK(![c isOpen]);
    [c insertChild:makeOutline(@"e") atIndex:0];
    CHECK([c isOpen]);
    [[c childAtIndex:0] removeFromParent];
    CHECK(![c isOpen]);
    raised = NO;
    @try {
        [c childAtIndex:0];
    } @catch (NSException *exception) {
        raised = [[exception name] isEqualToString:NSRangeException];
    }
    CHECK(raised);

    PDFDestination *destination = [[[PDFDestination alloc] initWithPage:[doc pageAtIndex:1]
                                                                atPoint:CGPointMake(1, 2)] autorelease];
    [c setDestination:destination];
    CHECK([[c action] isKindOfClass:[PDFActionGoTo class]] && [c destination] == destination);
    PDFActionURL *web = [[[PDFActionURL alloc] initWithURL:[NSURL URLWithString:@"https://example.org/"]] autorelease];
    [c setAction:web];
    CHECK([c action] == web && [c destination] == nil);
    [c setDestination:nil];
    CHECK([c action] == nil);

    [root setIsOpen:NO];
    CHECK([root isOpen]);
    [doc setOutlineRoot:nil];
    CHECK([doc outlineRoot] == nil && [root document] == nil && ![root isOpen]);

    // a child of the old root, held by nothing else, becomes the root
    PDFOutline *top = [[TestOutline alloc] init];
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    [top insertChild:makeOutline(@"kept") atIndex:0];
    [doc setOutlineRoot:top];
    [top release];
    [pool drain];
    pool = [[NSAutoreleasePool alloc] init];
    [doc setOutlineRoot:[[doc outlineRoot] childAtIndex:0]];
    [pool drain];
    CHECK([[[doc outlineRoot] label] isEqualToString:@"kept"]);
    CHECK([[doc outlineRoot] parent] == nil && [[doc outlineRoot] document] == doc);

    // a document's root moves: to another document, or into a tree
    PDFDocument *other = document(@"", [NSArray array]);
    PDFOutline *moved = makeOutline(@"moved");
    [doc setOutlineRoot:moved];
    [other setOutlineRoot:moved];
    CHECK([other outlineRoot] == moved && [moved document] == other && [doc outlineRoot] == nil);
    PDFOutline *holder = makeOutline(@"holder");
    [doc setOutlineRoot:holder];
    [holder insertChild:moved atIndex:0];
    CHECK([other outlineRoot] == nil && [moved parent] == holder && [moved document] == doc);

    // parent and document are weak
    pool = [[NSAutoreleasePool alloc] init];
    PDFOutline *parent = [[TestOutline alloc] init];
    PDFOutline *child = [makeOutline(@"child") retain];
    [parent insertChild:child atIndex:0];
    PDFDocument *gone = [[PDFDocument alloc] init];
    [gone setOutlineRoot:parent];
    CHECK([child document] == gone);
    [parent retain];
    [gone release];
    [pool drain];
    pool = [[NSAutoreleasePool alloc] init];
    CHECK([parent document] == nil && [child document] == nil);
    [parent release];
    [parent release];
    [pool drain];
    CHECK([child parent] == nil);
    [child release];

    // unknown messages still reach the stub forwarding
    [makeOutline(@"x") performSelector:NSSelectorFromString(@"darlingNoSuchMethod")];
    [web performSelector:NSSelectorFromString(@"darlingNoSuchMethod")];
}

@interface TestDelegate : NSObject <PDFViewDelegate>
{
@public
    NSURL *_url;
    int _finds;
}
@end
@implementation TestDelegate
- (void)PDFViewWillClickOnLink:(PDFView *)sender withURL:(NSURL *)url { _url = [url retain]; }
- (void)PDFViewPerformFind:(PDFView *)sender { _finds++; }
- (void)dealloc { [_url release]; [super dealloc]; }
@end

// Stands in for -[NSWorkspace openURL:], so that nothing is opened.
static NSMutableArray *g_opened;
static BOOL recordOpenURL(id self, SEL selector, NSURL *url)
{
    [g_opened addObject:[url absoluteString]];
    return YES;
}

static void testActions(void)
{
    PDFDocument *doc = document(@"", [NSArray array]);
    PDFDestination *third = [[[PDFDestination alloc] initWithPage:[doc pageAtIndex:2]
                                                          atPoint:CGPointMake(0, 0)] autorelease];
    PDFActionGoTo *goTo = [[[PDFActionGoTo alloc] initWithDestination:third] autorelease];
    CHECK([goTo destination] == third);
    PDFActionNamed *named = [[[PDFActionNamed alloc] initWithName:kPDFActionNamedPreviousPage] autorelease];
    CHECK([named name] == kPDFActionNamedPreviousPage && [[named type] isEqualToString:@"Named"]);
    NSURL *url = [NSURL URLWithString:@"https://example.org/"];
    PDFActionURL *web = [[[PDFActionURL alloc] initWithURL:url] autorelease];

    PDFActionGoTo *goToCopy = [[goTo copy] autorelease];
    PDFActionNamed *namedCopy = [[named copy] autorelease];
    PDFActionURL *webCopy = [[web copy] autorelease];
    [named setName:kPDFActionNamedFind];
    [web setURL:[NSURL URLWithString:@"https://example.com/"]];
    CHECK(goToCopy != goTo && [goToCopy destination] == third);
    CHECK([namedCopy name] == kPDFActionNamedPreviousPage);
    CHECK([[webCopy URL] isEqual:url]);

    PDFView *view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 200, 300)] autorelease];
    TestDelegate *delegate = [[[TestDelegate alloc] init] autorelease];
    [view setDocument:doc];
    [view setDelegate:delegate];
    [view performAction:goTo];
    CHECK([view currentPage] == [doc pageAtIndex:2]);
    [view performAction:namedCopy];
    CHECK([view currentPage] == [doc pageAtIndex:1]);
    [view performAction:named];
    CHECK(delegate->_finds == 1);
    [view performAction:[[[PDFActionNamed alloc] initWithName:kPDFActionNamedLastPage] autorelease]];
    CHECK([view currentPage] == [doc pageAtIndex:2]);
    [view performAction:[[[PDFActionNamed alloc] initWithName:kPDFActionNamedFirstPage] autorelease]];
    CHECK([view currentPage] == [doc pageAtIndex:0]);
    [view performAction:[[[PDFActionNamed alloc] initWithName:kPDFActionNamedNextPage] autorelease]];
    CHECK([view currentPage] == [doc pageAtIndex:1]);
    [view performAction:web];
    CHECK([delegate->_url isEqual:[web URL]]);
    [view setDelegate:nil];

    // without a delegate only web and mail links are opened
    g_opened = [NSMutableArray array];
    Method method = class_getInstanceMethod([[NSWorkspace sharedWorkspace] class], @selector(openURL:));
    CHECK(method != NULL);
    if (!method)
        return;
    IMP openURL = method_setImplementation(method, (IMP)recordOpenURL);
    NSArray *allowed = [NSArray arrayWithObjects:@"http://example.org/", @"HTTPS://example.org/",
        @"mailto:someone@example.org", nil];
    NSArray *refused = [NSArray arrayWithObjects:@"file:///tmp/nothing", @"ftp://example.org/",
        @"javascript:void(0)", @"relative/path", nil];
    for (NSString *link in [allowed arrayByAddingObjectsFromArray:refused])
        [view performAction:[[[PDFActionURL alloc] initWithURL:[NSURL URLWithString:link]] autorelease]];
    method_setImplementation(method, openURL);
    CHECK([g_opened isEqualToArray:allowed]);
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);

    @autoreleasepool {
        [NSApplication sharedApplication];
        testReading();
        testBroken();
        testHostile();
        testNames();
        testLarge();
        testTree();
        testActions();
    }

    if (g_failures) {
        printf("FAIL: pdfkit_outline, %d failures\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_outline\n");
    return 0;
}
