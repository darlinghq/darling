// Copyright (C) 2026 Darling developers
//
// NSTextAttachmentViewProvider, NSTextLineFragment attachment segments, NSTextLayoutFragment
// attachment layout, and NSTextLayoutManager provider caching.
// Provenance: macOS 26.1.0 (arm64) black-box probes P45 (A1-A3: base provider defaults, lazy loadView,
// (-1, -1) sentinel) and P45b (Case 2: client TextKit 2 stack subclass provider creation, parentView and
// textLayoutManager arguments, fragment sizing, textAttachmentViewProviders, and attachment frames).
// Checks marked "Darling's choice" document Darling-specific layout/caching details (such as fragment
// origin.x == 0 with padding inside frameForTextAttachmentAtLocation:, so total container X matches macOS).
// No display needed. Built without ARC:
//   clang -fno-objc-arc -framework AppKit -framework UIFoundation uifoundation-text-attachment-view-provider.m
#import <AppKit/AppKit.h>
#import <UIFoundation/NSTextAttachmentViewProvider.h>
#import <UIFoundation/NSTextElement.h>
#import <UIFoundation/NSTextLayoutFragment.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import <UIFoundation/NSTextLayoutManagerRenderingAttributes.h>
#import <UIFoundation/NSTextLineFragment.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

static BOOL near(CGFloat a, CGFloat b) {
    return fabs((double) (a - b)) < 0.5;
}

@interface NSTextContainer (AttachmentTest)
- (NSTextLayoutManager *) textLayoutManager;
@end

static NSTextLayoutManager *newStack(CGFloat width, NSTextContentStorage **csOut, NSTextContainer **tcOut) {
    NSTextContentStorage *cs = [[NSTextContentStorage alloc] init];
    NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
    [cs addTextLayoutManager: lm];
    NSTextContainer *tc = [[NSTextContainer alloc] initWithSize: NSMakeSize(width, 1e7)];
    lm.textContainer = tc;
    *csOut = cs;
    *tcOut = tc;
    return lm;
}

static NSString *attachmentCharString(void) {
    unichar ch = NSAttachmentCharacter;
    return [NSString stringWithCharacters: &ch length: 1];
}

// Counts loadView calls and can read self.view inside loadView to test the recursion guard.
@interface CountingProvider : NSTextAttachmentViewProvider {
@public
    int loadCount;
    BOOL createViewInLoad, readSelfViewInLoad, useCustomBounds;
    CGRect customBounds;
    NSSize viewSize;
}
@end

static int gProviderDeallocs;

@implementation CountingProvider
- (instancetype) initWithTextAttachment: (NSTextAttachment *) att parentView: (NSView *) pv
                      textLayoutManager: (NSTextLayoutManager *) lm location: (id<NSTextLocation>) loc
{
    if ((self = [super initWithTextAttachment: att parentView: pv textLayoutManager: lm location: loc]))
        viewSize = NSMakeSize(120, 48);
    return self;
}
- (void) dealloc { gProviderDeallocs++; [super dealloc]; }
- (void) loadView {
    loadCount++;
    if (readSelfViewInLoad)
        (void) [self view];
    if (createViewInLoad) {
        NSView *v = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, viewSize.width, viewSize.height)];
        [self setView: v];
        [v release];
    }
}
- (CGRect) attachmentBoundsForAttributes: (NSDictionary *) attrs location: (id<NSTextLocation>) loc
                           textContainer: (NSTextContainer *) tc proposedLineFragment: (CGRect) proposed
                                position: (CGPoint) pos
{
    return useCustomBounds ? customBounds : [super attachmentBoundsForAttributes: attrs location: loc
                                            textContainer: tc proposedLineFragment: proposed position: pos];
}
@end

// Subclass that overrides -location with its own ivar and ignores _setLocation:.
@interface FixedLocationProvider : CountingProvider {
    id<NSTextLocation> _fixedLocation;
}
@end

static int gFixedLocationInitCalls;

@implementation FixedLocationProvider
- (instancetype) initWithTextAttachment: (NSTextAttachment *) att parentView: (NSView *) pv
                      textLayoutManager: (NSTextLayoutManager *) lm location: (id<NSTextLocation>) loc
{
    if ((self = [super initWithTextAttachment: att parentView: pv textLayoutManager: lm location: loc])) {
        gFixedLocationInitCalls++;
        _fixedLocation = [(id) loc retain];
    }
    return self;
}
- (void) dealloc {
    [(id) _fixedLocation release];
    [super dealloc];
}
- (id<NSTextLocation>) location {
    return _fixedLocation;
}
@end

// Overrides viewProviderForParentView: without registering a fileType (P45b Case 2 shape).
@interface DirectProviderAttachment : NSTextAttachment {
@public
    int createCount;
    Class providerClass;
    NSView *seenParentView;
    NSTextLayoutManager *seenLayoutManager;
    CGRect providerBounds;
    BOOL providerUsesCustomBounds, providerTracksBounds;
    NSSize providerViewSize;
}
@end

@implementation DirectProviderAttachment
- (instancetype) init {
    if ((self = [super initWithData: nil ofType: nil])) {
        providerClass = [CountingProvider class];
        providerBounds = CGRectMake(0, 0, 180, 72);
        providerUsesCustomBounds = YES;
        providerTracksBounds = YES;
        providerViewSize = NSMakeSize(180, 72);
    }
    return self;
}
- (NSTextAttachmentViewProvider *) viewProviderForParentView: (NSView *) parentView
                                                    location: (id<NSTextLocation>) location
                                               textContainer: (NSTextContainer *) textContainer
{
    createCount++;
    seenParentView = parentView;
    seenLayoutManager = [textContainer respondsToSelector: @selector(textLayoutManager)]
            ? [textContainer textLayoutManager] : nil;
    Class cls = providerClass != Nil ? providerClass : [CountingProvider class];
    CountingProvider *p = [[cls alloc] initWithTextAttachment: self parentView: parentView
                                            textLayoutManager: seenLayoutManager location: location];
    p->createViewInLoad = YES;
    p->useCustomBounds = providerUsesCustomBounds;
    p->customBounds = providerBounds;
    p->viewSize = providerViewSize;
    [p setTracksTextAttachmentViewBounds: providerTracksBounds];
    return [p autorelease];
}
@end

static void testBaseProviderP45(void) {
    NSTextContentStorage *cs;
    NSTextContainer *tc;
    NSTextLayoutManager *lm = newStack(300, &cs, &tc);
    id<NSTextLocation> loc = [[cs documentRange] location];
    NSDictionary *empty = [NSDictionary dictionary];
    CGRect prop = CGRectMake(0, 0, 300, 0);

    // P45 A1-A2: defaults, lazy single-shot loadView with recursion guard, 0x0 bounds when view == nil.
    NSTextAttachment *att = [[NSTextAttachment alloc] initWithData: nil ofType: nil];
    CountingProvider *p = [[CountingProvider alloc] initWithTextAttachment: att parentView: nil
                                                         textLayoutManager: lm location: loc];
    p->readSelfViewInLoad = YES;
    CHECK([p textAttachment] == att && [p textLayoutManager] == lm && [[p location] isEqual: loc],
          "P45 A1: textAttachment, textLayoutManager, and location stored");
    CHECK(![p tracksTextAttachmentViewBounds], "P45 A1: tracksTextAttachmentViewBounds defaults to NO");
    CHECK([p view] == nil && p->loadCount == 1, "P45 A2: lazy loadView called once without recursing");
    CHECK([p view] == nil && p->loadCount == 1, "P45 A2: second view read does not re-call loadView");
    CGRect zeroBounds = [p attachmentBoundsForAttributes: empty location: loc textContainer: tc
                                    proposedLineFragment: prop position: CGPointZero];
    CHECK(CGRectEqualToRect(zeroBounds, CGRectZero), "P45 A2: nil view returns CGRectZero bounds");
    [p release];

    // P45 A3: pre-set view skips loadView; non-nil view returns (-1, -1) sentinel for tracks=NO and YES.
    CountingProvider *p2 = [[CountingProvider alloc] initWithTextAttachment: att parentView: nil
                                                          textLayoutManager: lm location: loc];
    p2->createViewInLoad = YES;
    NSView *preset = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 50, 25)];
    [p2 setView: preset];
    CHECK([p2 view] == preset && p2->loadCount == 0, "P45 A3: setView: pre-set skips loadView");
    CGRect s1 = [p2 attachmentBoundsForAttributes: empty location: loc textContainer: tc
                             proposedLineFragment: prop position: CGPointZero];
    CHECK(near(s1.size.width, -1) && near(s1.size.height, -1), "P45 A3: tracks=NO returns (-1, -1) sentinel");
    [p2 setTracksTextAttachmentViewBounds: YES];
    CGRect s2 = [p2 attachmentBoundsForAttributes: empty location: loc textContainer: tc
                             proposedLineFragment: prop position: CGPointZero];
    CHECK(near(s2.size.width, -1) && near(s2.size.height, -1), "P45 A3: tracks=YES returns (-1, -1) sentinel");
    [preset release];
    [p2 release];

    // Registered provider class receives [textContainer textLayoutManager].
    NSString *uti = @"org.darlinghq.test.registered-provider";
    [NSTextAttachment registerTextAttachmentViewProviderClass: [CountingProvider class] forFileType: uti];
    NSTextAttachment *regAtt = [[NSTextAttachment alloc] initWithData: nil ofType: uti];
    NSTextAttachmentViewProvider *regProv = [regAtt viewProviderForParentView: nil location: loc textContainer: tc];
    CHECK(regProv != nil && [regProv textLayoutManager] == lm,
          "NSTextAttachment viewProviderForParentView: passes [textContainer textLayoutManager]");
    [regAtt release];

#if __OBJC2__
    CountingProvider *weakProv = nil;
    @autoreleasepool {
        NSTextAttachment *tmpAtt = [[NSTextAttachment alloc] initWithData: nil ofType: nil];
        NSTextLayoutManager *tmpLM = [[NSTextLayoutManager alloc] init];
        weakProv = [[CountingProvider alloc] initWithTextAttachment: tmpAtt parentView: nil
                                                  textLayoutManager: tmpLM location: loc];
        [tmpAtt release];
        [tmpLM release];
    }
    @autoreleasepool {
        CHECK([weakProv textAttachment] == nil && [weakProv textLayoutManager] == nil,
              "P45 A1: weak textAttachment and textLayoutManager zero on dealloc");
    }
    [weakProv release];
#endif

    [att release]; [tc release]; [lm release]; [cs release];
}

static void testSubclassLayoutAndSentinelP45b(void) {
    NSTextContentStorage *cs;
    NSTextContainer *tc;
    NSTextLayoutManager *lm = newStack(300, &cs, &tc);
    NSTextView *tv = [[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200) textContainer: tc];

    DirectProviderAttachment *att = [[DirectProviderAttachment alloc] init];
    NSMutableAttributedString *doc = [[NSMutableAttributedString alloc] initWithString: @"Hello\n"];
    [doc appendAttributedString: [NSAttributedString attributedStringWithAttachment: att]];
    [doc appendAttributedString: [[[NSAttributedString alloc] initWithString: @"\n"] autorelease]];
    [cs setAttributedString: doc];
    [lm ensureLayoutForRange: [lm documentRange]];

    id<NSTextLocation> attLoc = [cs locationFromLocation: [[cs documentRange] location] withOffset: 6];
    NSTextLayoutFragment *frag = [lm textLayoutFragmentForLocation: attLoc];
    CHECK(att->createCount == 1 && ![att usesTextAttachmentView],
          "Darling's choice: provider created when allowsTextAttachmentView=YES even if usesTextAttachmentView=NO");
    CHECK(att->seenParentView == tv && att->seenLayoutManager == lm,
          "P45b Case 2: parentView is NSTextView and textLayoutManager is [textContainer textLayoutManager]");
    CHECK([[frag textAttachmentViewProviders] count] == 1, "P45b Case 2: fragment exposes provider");
    CGRect fragFrame = [frag layoutFragmentFrame];
    CHECK(fragFrame.size.height >= 72.0 && fragFrame.size.height < 85.0,
          "P45b Case 2: fragment height reflects 72pt attachment");
    NSTextAttachmentViewProvider *prov = [[frag textAttachmentViewProviders] objectAtIndex: 0];
    CGRect attFrame = [frag frameForTextAttachmentAtLocation: [prov location]];
    // Darling's choice: fragment origin.x is 0 and frameForTextAttachmentAtLocation: includes padding (5pt).
    CHECK(near(fragFrame.origin.x + attFrame.origin.x, [tc lineFragmentPadding]) &&
          near(attFrame.size.width, 180.0) && near(attFrame.size.height, 72.0),
          "P45b Case 2 + Darling's choice: attachment frame 180x72 at container X == padding");
    CHECK(CGRectEqualToRect([frag frameForTextAttachmentAtLocation: [[cs documentRange] location]], CGRectZero),
          "frameForTextAttachmentAtLocation: returns CGRectZero for non-attachment location");

    // Sentinel (-1, -1) resolves via [provider view].bounds.size.
    DirectProviderAttachment *sentinelAtt = [[DirectProviderAttachment alloc] init];
    sentinelAtt->providerUsesCustomBounds = NO;
    sentinelAtt->providerViewSize = NSMakeSize(144, 54);
    [cs setAttributedString: [NSAttributedString attributedStringWithAttachment: sentinelAtt]];
    [lm ensureLayoutForRange: [lm documentRange]];
    NSTextLayoutFragment *sFrag = [lm textLayoutFragmentForLocation: [[cs documentRange] location]];
    NSTextAttachmentViewProvider *sProv = [[sFrag textAttachmentViewProviders] objectAtIndex: 0];
    CGRect sFrame = [sFrag frameForTextAttachmentAtLocation: [sProv location]];
    CHECK(near(sFrame.size.width, 144.0) && near(sFrame.size.height, 54.0),
          "P45 A3 sentinel: (-1, -1) bounds resolved from [provider view].bounds.size");

    [sentinelAtt release]; [doc release]; [att release]; [tv release]; [tc release]; [lm release]; [cs release];
}

static void testInlineGeometryAndWrapping(void) {
    NSTextContentStorage *cs;
    NSTextContainer *tc;
    NSTextLayoutManager *lm = newStack(400, &cs, &tc);

    DirectProviderAttachment *att = [[DirectProviderAttachment alloc] init];
    att->providerBounds = CGRectMake(0, 0, 100, 30);
    NSMutableAttributedString *inlineStr = [[NSMutableAttributedString alloc] initWithString: @"AB"];
    [inlineStr appendAttributedString: [NSAttributedString attributedStringWithAttachment: att]];
    [inlineStr appendAttributedString: [[[NSAttributedString alloc] initWithString: @"CD"] autorelease]];
    [cs setAttributedString: inlineStr];
    [lm ensureLayoutForRange: [lm documentRange]];

    NSTextLayoutFragment *frag = [lm textLayoutFragmentForLocation: [[cs documentRange] location]];
    NSTextLineFragment *line = [[frag textLineFragments] objectAtIndex: 0];
    CGFloat xAtt = [line locationForCharacterAtIndex: 2].x;
    CGFloat xAfter = [line locationForCharacterAtIndex: 3].x;
    CHECK(xAtt > 0 && near(xAfter - xAtt, 100.0),
          "inline attachment: locationForCharacterAtIndex: advances by attachment width");
    CHECK([line characterIndexForPoint: CGPointMake(xAtt + 50.0, 5.0)] == 2,
          "inline attachment: characterIndexForPoint: inside slot returns attachment index");
    CHECK([line characterIndexForPoint: CGPointMake(xAfter + 1.0, 5.0)] >= 3,
          "inline attachment: characterIndexForPoint: past slot returns trailing text index");

    // Narrow container wraps text + wide attachment onto separate lines.
    [tc setContainerSize: NSMakeSize(150, 1e7)];
    DirectProviderAttachment *wide = [[DirectProviderAttachment alloc] init];
    wide->providerBounds = CGRectMake(0, 0, 120, 40);
    NSMutableAttributedString *wrapStr = [[NSMutableAttributedString alloc] initWithString: @"hello world "];
    [wrapStr appendAttributedString: [NSAttributedString attributedStringWithAttachment: wide]];
    [wrapStr appendAttributedString: [[[NSAttributedString alloc] initWithString: @" tail"] autorelease]];
    [cs setAttributedString: wrapStr];
    [lm ensureLayoutForRange: [lm documentRange]];

    NSTextLayoutFragment *wFrag = [lm textLayoutFragmentForLocation: [[cs documentRange] location]];
    NSTextAttachmentViewProvider *wProv = [[wFrag textAttachmentViewProviders] objectAtIndex: 0];
    CGRect wFrame = [wFrag frameForTextAttachmentAtLocation: [wProv location]];
    CHECK([[wFrag textLineFragments] count] >= 2 && wFrame.origin.y > 0 && near(wFrame.size.width, 120.0),
          "wrapping with wide attachment places attachment on a wrapped line");

    [wrapStr release]; [wide release]; [inlineStr release]; [att release]; [tc release]; [lm release]; [cs release];
}

static BOOL bitmapIsAllWhite(const unsigned char *buf, size_t bytes) {
    for (size_t i = 0; i < bytes; i++)
        if (buf[i] != 255)
            return NO;
    return YES;
}

static void testRenderingAttributesSkipsAttachmentGlyph(void) {
    NSTextContentStorage *cs;
    NSTextContainer *tc;
    NSTextLayoutManager *lm = newStack(200, &cs, &tc);
    const int w = 100, h = 60;
    size_t bytes = (size_t) (w * h * 4);
    unsigned char *buf = (unsigned char *) malloc(bytes);
    CGColorSpaceRef csRGB = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(buf, w, h, 8, w * 4, csRGB, kCGImageAlphaPremultipliedLast);
    CGContextTranslateCTM(ctx, 0, h);
    CGContextScaleCTM(ctx, 1, -1);

    // Negative control: drawing a plain visible character renders non-white pixels into the same bitmap.
    NSMutableAttributedString *vis = [[NSMutableAttributedString alloc] initWithString: @"W"];
    [vis addAttribute: NSForegroundColorAttributeName value: [NSColor blackColor] range: NSMakeRange(0, 1)];
    [cs setAttributedString: vis];
    [lm ensureLayoutForRange: [lm documentRange]];
    memset(buf, 255, bytes);
    [[lm textLayoutFragmentForLocation: [[cs documentRange] location]] drawAtPoint: CGPointZero inContext: ctx];
    CHECK(!bitmapIsAllWhite(buf, bytes), "negative control: visible glyph renders into bitmap context");
    [vis release];

    DirectProviderAttachment *att = [[DirectProviderAttachment alloc] init];
    att->providerBounds = CGRectMake(0, 0, 80, 40);
    NSMutableAttributedString *s = [[NSMutableAttributedString alloc] initWithString: attachmentCharString()];
    [s addAttribute: NSAttachmentAttributeName value: att range: NSMakeRange(0, 1)];
    [s addAttribute: NSForegroundColorAttributeName value: [NSColor blackColor] range: NSMakeRange(0, 1)];
    [cs setAttributedString: s];
    [lm ensureLayoutForRange: [lm documentRange]];
    NSTextLayoutFragment *frag = [lm textLayoutFragmentForLocation: [[cs documentRange] location]];
    memset(buf, 255, bytes);
    [frag drawAtPoint: CGPointZero inContext: ctx];
    CHECK(bitmapIsAllWhite(buf, bytes), "drawing standalone attachment skips U+FFFC glyph");

    [lm addRenderingAttribute: NSForegroundColorAttributeName value: [NSColor blackColor] forTextRange: [lm documentRange]];
    memset(buf, 255, bytes);
    [frag drawAtPoint: CGPointZero inContext: ctx];
    CHECK(bitmapIsAllWhite(buf, bytes), "rendering-attributes draw path (shown != nil) skips U+FFFC glyph");

    CGContextRelease(ctx); CGColorSpaceRelease(csRGB); free(buf);
    [s release]; [att release]; [tc release]; [lm release]; [cs release];
}

static void testProviderCacheReuseAndEviction(void) {
    NSTextContentStorage *cs;
    NSTextContainer *tc;
    NSTextLayoutManager *lm = newStack(300, &cs, &tc);

    DirectProviderAttachment *att = [[DirectProviderAttachment alloc] init];
    gProviderDeallocs = 0;
    NSTextAttachmentViewProvider *firstProv = nil;

    @autoreleasepool {
        [cs setAttributedString: [NSAttributedString attributedStringWithAttachment: att]];
        [lm ensureLayoutForRange: [lm documentRange]];
        NSTextLayoutFragment *f1 = [lm textLayoutFragmentForLocation: [[cs documentRange] location]];
        firstProv = [[f1 textAttachmentViewProviders] objectAtIndex: 0];
        CHECK(att->createCount == 1 && firstProv != nil, "cache: initial layout creates one provider");
    }

    @autoreleasepool {
        NSTextStorage *ts = [cs textStorage];
        [ts beginEditing];
        [ts replaceCharactersInRange: NSMakeRange(0, 0) withString: @"Prefix\n"];
        [ts endEditing];
        [lm ensureLayoutForRange: [lm documentRange]];
        id<NSTextLocation> newLoc = [cs locationFromLocation: [[cs documentRange] location] withOffset: 7];
        NSTextLayoutFragment *f2 = [lm textLayoutFragmentForLocation: newLoc];
        NSTextAttachmentViewProvider *reused = [[f2 textAttachmentViewProviders] objectAtIndex: 0];
        CGRect frame = [f2 frameForTextAttachmentAtLocation: [reused location]];
        CHECK(att->createCount == 1 && reused == firstProv,
              "cache: edit above attachment reuses existing provider (Darling's choice)");
        CHECK([[reused location] isEqual: newLoc] && near(frame.size.width, 180.0),
              "cache: reused provider location updated to shifted offset (Darling's choice)");
    }

    @autoreleasepool {
        NSTextStorage *ts = [cs textStorage];
        [ts beginEditing];
        [ts replaceCharactersInRange: NSMakeRange(7, 1) withString: @""];
        [ts endEditing];
    }
    CHECK(gProviderDeallocs == 1, "cache: deleting attachment evicts and releases cached provider (Darling's choice)");

    [att release]; [tc release]; [lm release]; [cs release];
}

static void testFixedLocationProviderShiftAndReuse(void) {
    NSTextContentStorage *cs;
    NSTextContainer *tc;
    NSTextLayoutManager *lm = newStack(300, &cs, &tc);

    DirectProviderAttachment *att = [[DirectProviderAttachment alloc] init];
    att->providerClass = [FixedLocationProvider class];
    gFixedLocationInitCalls = 0;
    gProviderDeallocs = 0;

    NSTextAttachmentViewProvider *initialProv = nil;
    @autoreleasepool {
        NSMutableAttributedString *doc = [[NSMutableAttributedString alloc] initWithString: @"Hello\n"];
        [doc appendAttributedString: [NSAttributedString attributedStringWithAttachment: att]];
        [cs setAttributedString: doc];
        [doc release];
        [lm ensureLayoutForRange: [lm documentRange]];

        id<NSTextLocation> loc6 = [cs locationFromLocation: [[cs documentRange] location] withOffset: 6];
        NSTextLayoutFragment *f1 = [lm textLayoutFragmentForLocation: loc6];
        initialProv = [[f1 textAttachmentViewProviders] objectAtIndex: 0];
        CGRect r1 = [f1 frameForTextAttachmentAtLocation: [initialProv location]];
        CHECK(gFixedLocationInitCalls == 1 && [[initialProv location] isEqual: loc6],
              "fixed-location provider: initial layout at offset 6");
        CHECK(near(r1.size.width, 180.0) && near(r1.size.height, 72.0),
              "fixed-location provider: initial frameForTextAttachmentAtLocation: is 180x72");
    }

    NSTextAttachmentViewProvider *shiftedProv = nil;
    @autoreleasepool {
        NSTextStorage *ts = [cs textStorage];
        [ts beginEditing];
        [ts replaceCharactersInRange: NSMakeRange(0, 0) withString: @"Prefix "];
        [ts endEditing];
        [lm ensureLayoutForRange: [lm documentRange]];

        id<NSTextLocation> loc13 = [cs locationFromLocation: [[cs documentRange] location] withOffset: 13];
        NSTextLayoutFragment *f2 = [lm textLayoutFragmentForLocation: loc13];
        shiftedProv = [[f2 textAttachmentViewProviders] objectAtIndex: 0];
        CGRect r2 = [f2 frameForTextAttachmentAtLocation: [shiftedProv location]];
        CHECK(gFixedLocationInitCalls == 2 && shiftedProv != initialProv && [[shiftedProv location] isEqual: loc13],
              "fixed-location provider: edit above recreates provider with offset 13");
        CHECK(near(r2.size.width, 180.0) && near(r2.size.height, 72.0),
              "fixed-location provider: shifted frameForTextAttachmentAtLocation: stays 180x72");
    }
    CHECK(gProviderDeallocs == 1,
          "fixed-location provider: replaced stale provider is released from cache");

    @autoreleasepool {
        NSTextStorage *ts = [cs textStorage];
        [ts beginEditing];
        [ts replaceCharactersInRange: NSMakeRange([ts length], 0) withString: @" tail"];
        [ts endEditing];
        [lm ensureLayoutForRange: [lm documentRange]];

        id<NSTextLocation> loc13 = [cs locationFromLocation: [[cs documentRange] location] withOffset: 13];
        NSTextLayoutFragment *f3 = [lm textLayoutFragmentForLocation: loc13];
        NSTextAttachmentViewProvider *reusedProv = [[f3 textAttachmentViewProviders] objectAtIndex: 0];
        CGRect r3 = [f3 frameForTextAttachmentAtLocation: [reusedProv location]];
        CHECK(gFixedLocationInitCalls == 2 && reusedProv == shiftedProv && [[reusedProv location] isEqual: loc13],
              "fixed-location provider: edit after attachment reuses provider without recreating");
        CHECK(near(r3.size.width, 180.0) && near(r3.size.height, 72.0),
              "fixed-location provider: reused frameForTextAttachmentAtLocation: stays 180x72");
    }

    [att release]; [tc release]; [lm release]; [cs release];
}

int main(void) {
    @autoreleasepool {
        testBaseProviderP45();
        testSubclassLayoutAndSentinelP45b();
        testInlineGeometryAndWrapping();
        testRenderingAttributesSkipsAttachmentGlyph();
        testProviderCacheReuseAndEviction();
        testFixedLocationProviderShiftAndReuse();
    }
    if (failures == 0)
        printf("PASS uifoundation-text-attachment-view-provider\n");
    return failures != 0;
}
