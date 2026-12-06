// NSTextLayoutFragment -drawAtPoint:inContext: draws underlines and strikethroughs: the text's own
// (NSUnderlineStyleAttributeName, NSStrikethroughStyleAttributeName, their colour attributes) and the text layout manager's
// rendering attributes, which win over the text's. The line hangs below the baseline (underline) or crosses the lower case
// letters (strikethrough), spans exactly the characters that have it, and is in the foreground colour unless the attributes name
// another. Thick is thicker, double is two lines, the dot and dash patterns leave gaps. The fragment is drawn into a bitmap and
// its pixels are counted; before this change the fragment drew the characters only.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

enum { W = 400, H = 80, PAD = 5 };
// Large type, so that the lines are several pixels thick and sit clear of the baseline whatever the font's metrics.
static CGFloat cw, ascent, descent;

static NSFont *font(void) { return [NSFont userFixedPitchFontOfSize:32]; }
// The context's fill colour while the fragment is drawn.
static CGFloat fillRGB[3] = { 0, 0, 0 };

// A fragment for the text; `decorate` adds attributes to the text, `render` to the layout manager.
typedef void (^Decorate)(NSMutableAttributedString *text);
typedef void (^Render)(NSTextLayoutManager *manager, NSTextContentStorage *storage);
static NSTextLayoutFragment *fragmentFor(NSString *string, Decorate decorate, Render render)
{
    NSMutableAttributedString *text = [[[NSMutableAttributedString alloc] initWithString:string
            attributes:@{ NSFontAttributeName: font() }] autorelease];
    if (decorate) decorate(text);
    NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
    [storage setAttributedString:text];
    NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
    [storage addTextLayoutManager:manager];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithSize:NSMakeSize(W - 10, 1e6)] autorelease];
    [container setLineFragmentPadding:PAD];
    [manager setTextContainer:container];
    if (render) render(manager, storage);
    // The storage and manager must outlive the drawing: keep them for the process.
    [storage retain];
    return [manager textLayoutFragmentForLocation:[[storage documentRange] location]];
}

static unsigned char *draw(NSTextLayoutFragment *fragment, BOOL flipped)
{
    unsigned char *px = calloc(W * H, 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(px, W, H, 8, W * 4, cs, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, W, H));
    if (flipped) {
        CGContextTranslateCTM(ctx, 0, H);
        CGContextScaleCTM(ctx, 1, -1);
    }
    CGContextSetRGBFillColor(ctx, fillRGB[0], fillRGB[1], fillRGB[2], 1);
    [fragment drawAtPoint:CGPointMake(0, flipped ? 5 : H - 5) inContext:ctx];
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
    return px;
}

typedef BOOL (^Pixel)(const unsigned char *p);
static Pixel anyInk = ^BOOL(const unsigned char *p) { return p[0] < 200 || p[1] < 200 || p[2] < 200; };
static Pixel redInk = ^BOOL(const unsigned char *p) { return p[0] > 150 && p[0] - p[1] > 60 && abs(p[1] - p[2]) < 40; };
static Pixel greenInk = ^BOOL(const unsigned char *p) { return p[1] > 150 && p[1] - p[0] > 60 && abs(p[0] - p[2]) < 40; };
static Pixel blueInk = ^BOOL(const unsigned char *p) { return p[2] > 150 && p[2] - p[0] > 60 && abs(p[0] - p[1]) < 40; };

// Pixels matching in the columns of characters [from, to) and the rows [y0, y1).
static int count(unsigned char *px, NSUInteger from, NSUInteger to, int y0, int y1, Pixel match)
{
    int n = 0;
    for (int row = MAX(y0, 0); row < y1 && row < H; row++)
        for (int col = (int)(PAD + from * cw + 0.5); col < (int)(PAD + to * cw - 0.5) && col < W; col++)
            if (match(px + (row * W + col) * 4)) n++;
    return n;
}
// Rows with a matching pixel in the columns of characters [from, to), between y0 and y1.
static int rows(unsigned char *px, NSUInteger from, NSUInteger to, int y0, int y1, Pixel match)
{
    int n = 0;
    for (int row = MAX(y0, 0); row < y1 && row < H; row++)
        if (count(px, from, to, row, row + 1, match) > 0) n++;
    return n;
}
// Columns with a matching pixel in the rows [y0, y1).
static int columns(unsigned char *px, NSUInteger from, NSUInteger to, int y0, int y1, Pixel match)
{
    int n = 0;
    for (int col = (int)(PAD + from * cw + 0.5); col < (int)(PAD + to * cw - 0.5); col++)
        for (int row = y0; row < y1; row++)
            if (match(px + (row * W + col) * 4)) { n++; break; }
    return n;
}
static double darkness(unsigned char *px, NSUInteger from, NSUInteger to, int y0, int y1)
{
    double sum = 0;
    for (int row = y0; row < y1; row++)
        for (int col = (int)(PAD + from * cw + 0.5); col < (int)(PAD + to * cw - 0.5); col++)
            sum += 255 - px[(row * W + col) * 4 + 1];
    return sum;
}

static NSColor *rgb(CGFloat r, CGFloat g, CGFloat b) { return [NSColor colorWithCalibratedRed:r green:g blue:b alpha:1]; }

int main(void)
{
    @autoreleasepool {
        NSFont *f = font();
        UniChar m = 'm';
        CGGlyph glyph;
        CGSize advance;
        CTFontGetGlyphsForCharacters((CTFontRef)f, &m, &glyph, 1);
        CTFontGetAdvancesForGlyphs((CTFontRef)f, kCTFontOrientationHorizontal, &glyph, &advance, 1);
        cw = advance.width;
        ascent = CTFontGetAscent((CTFontRef)f);
        descent = CTFontGetDescent((CTFontRef)f);
        fprintf(stderr, "font metrics: advance %.2f ascent %.2f descent %.2f underline position %.2f thickness %.2f x height %.2f\n",
                cw, ascent, descent, CTFontGetUnderlinePosition((CTFontRef)f), CTFontGetUnderlineThickness((CTFontRef)f),
                CTFontGetXHeight((CTFontRef)f));
        // The glyphs sit between the top of the line (5) and the baseline; the underline is below the baseline.
        int baseline = (int)(5 + ascent + 0.5);
        int below0 = baseline + 1, below1 = H;
        // For the strikethrough: the rows above the baseline, where "H" is the only ink.
        int above0 = baseline - (int)CTFontGetCapHeight((CTFontRef)f), above1 = baseline;

        NSRange second = NSMakeRange(5, 4);
        Decorate underlineSecond = ^(NSMutableAttributedString *t) {
            [t addAttribute:NSUnderlineStyleAttributeName value:[NSNumber numberWithInteger:1] range:second];
        };

        // Underline from the text's attributes, in both orientations of the context.
        for (int flipped = 1; flipped >= 0; flipped--) {
            unsigned char *plain = draw(fragmentFor(@"HHHH HHHH", nil, nil), flipped);
            expect(count(plain, 0, 9, below0, below1, anyInk) == 0, "text without an underline has no ink below the baseline");
            unsigned char *under = draw(fragmentFor(@"HHHH HHHH", underlineSecond, nil), flipped);
            expect(columns(under, 5, 9, below0, below1, anyInk) >= (int)(4 * cw) - 3,
                   flipped ? "an underline spans the characters that have it (y down)" : "an underline spans the characters that have it (y up)");
            expect(count(under, 0, 4, below0, below1, anyInk) == 0, "and only those characters");
            expect(count(under, 5, 9, above0, above1, anyInk) == count(plain, 5, 9, above0, above1, anyInk),
                   "an underline does not change the characters");
            expect(count(under, 5, 9, below0, below1, ^BOOL(const unsigned char *p) { return p[0] < 100 && p[1] < 100 && p[2] < 100; }) > 0,
                   "an underline is in the text's colour (black here)");
            free(plain);
            free(under);
        }

        // Colours: the underline colour attribute, else the foreground colour (the text's, then the rendering attributes').
        unsigned char *px = draw(fragmentFor(@"HHHH HHHH", ^(NSMutableAttributedString *t) {
            underlineSecond(t);
            [t addAttribute:NSUnderlineColorAttributeName value:rgb(1, 0, 0) range:second];
        }, nil), YES);
        expect(count(px, 5, 9, below0, below1, redInk) > 0, "an underline colour attribute colours the underline");
        free(px);
        px = draw(fragmentFor(@"HHHH HHHH", ^(NSMutableAttributedString *t) {
            underlineSecond(t);
            [t addAttribute:NSForegroundColorAttributeName value:rgb(0, 0, 1) range:second];
        }, nil), YES);
        expect(count(px, 5, 9, below0, below1, blueInk) > 0, "an underline without a colour takes the text's foreground colour");
        free(px);
        px = draw(fragmentFor(@"HHHH HHHH", underlineSecond, ^(NSTextLayoutManager *mgr, NSTextContentStorage *s) {
            [mgr setRenderingAttributes:@{ NSForegroundColorAttributeName: rgb(0, 0, 1) } forTextRange:testRange(s, 5, 9)];
        }), YES);
        expect(count(px, 5, 9, below0, below1, blueInk) > 0, "an underline takes the rendering foreground colour");
        free(px);

        // Without a colour attribute the underline is in the context's fill colour, as the text is.
        fillRGB[0] = 0; fillRGB[1] = 0; fillRGB[2] = 1;
        px = draw(fragmentFor(@"HHHH HHHH", underlineSecond, nil), YES);
        expect(count(px, 5, 9, below0, below1, blueInk) > 0, "an underline without a colour is in the context's fill colour");
        free(px);
        fillRGB[2] = 0;

        // A background colour attribute of the text is filled under its characters, and a rendering one wins.
        Decorate backgroundSecond = ^(NSMutableAttributedString *t) {
            [t addAttribute:NSBackgroundColorAttributeName value:rgb(0, 1, 0) range:second];
        };
        px = draw(fragmentFor(@"HHHH HHHH", backgroundSecond, nil), YES);
        expect(count(px, 5, 9, 5, 5 + (int)(ascent + descent) - 2, greenInk) > (int)(3 * cw * 10), "the text's background colour is filled");
        expect(count(px, 0, 4, 0, H, greenInk) == 0, "and only under its characters");
        free(px);
        px = draw(fragmentFor(@"HHHH HHHH", backgroundSecond, ^(NSTextLayoutManager *mgr, NSTextContentStorage *s) {
            [mgr setRenderingAttributes:@{ NSBackgroundColorAttributeName: rgb(1, 0, 0) } forTextRange:testRange(s, 5, 9)];
        }), YES);
        expect(count(px, 5, 9, 5, 5 + (int)(ascent + descent) - 2, redInk) > (int)(3 * cw * 10) && count(px, 5, 9, 0, H, greenInk) == 0,
               "a rendering background colour wins over the text's");
        free(px);

        // Rendering attributes draw an underline the text has not, and override the text's.
        px = draw(fragmentFor(@"HHHH HHHH", nil, ^(NSTextLayoutManager *mgr, NSTextContentStorage *s) {
            [mgr setRenderingAttributes:@{ NSUnderlineStyleAttributeName: [NSNumber numberWithInteger:1],
                                           NSUnderlineColorAttributeName: rgb(1, 0, 0) } forTextRange:testRange(s, 5, 9)];
        }), YES);
        expect(columns(px, 5, 9, below0, below1, redInk) >= (int)(4 * cw) - 3, "a rendering attribute underline is drawn");
        expect(count(px, 0, 4, below0, below1, anyInk) == 0, "only where it is set");
        free(px);
        px = draw(fragmentFor(@"HHHH HHHH", underlineSecond, ^(NSTextLayoutManager *mgr, NSTextContentStorage *s) {
            [mgr setRenderingAttributes:@{ NSUnderlineStyleAttributeName: [NSNumber numberWithInteger:0] } forTextRange:testRange(s, 5, 9)];
        }), YES);
        expect(count(px, 5, 9, below0, below1, anyInk) == 0, "a rendering attribute with no style removes the text's underline");
        free(px);

        // Styles: thick has more ink than single, double two lines, dot and dash leave gaps.
        double singleInk, singleRows;
        {
            unsigned char *single = draw(fragmentFor(@"HHHH HHHH", underlineSecond, nil), YES);
            singleInk = darkness(single, 5, 9, below0, below1);
            singleRows = rows(single, 5, 9, below0, below1, anyInk);
            free(single);
        }
        NSInteger styles[] = { 2, 9, NSUnderlinePatternDot | 1, NSUnderlinePatternDash | 1 };
        double inks[4];
        int gaps[4];
        for (int i = 0; i < 4; i++) {
            NSInteger style = styles[i];
            unsigned char *p = draw(fragmentFor(@"HHHH HHHH", ^(NSMutableAttributedString *t) {
                [t addAttribute:NSUnderlineStyleAttributeName value:[NSNumber numberWithInteger:style] range:second];
            }, nil), YES);
            inks[i] = darkness(p, 5, 9, below0, below1);
            gaps[i] = (int)(4 * cw) - columns(p, 5, 9, below0, below1, anyInk);
            free(p);
        }
        expect(inks[0] > 1.5 * singleInk, "a thick underline has more ink than a single one");
        expect(inks[1] > 1.5 * singleInk, "a double underline has more ink than a single one");
        {
            unsigned char *p = draw(fragmentFor(@"HHHH HHHH", ^(NSMutableAttributedString *t) {
                [t addAttribute:NSUnderlineStyleAttributeName value:[NSNumber numberWithInteger:9] range:second];
            }, nil), YES);
            expect(rows(p, 5, 9, below0, below1, anyInk) > singleRows + 1, "a double underline covers more rows than a single one");
            free(p);
        }
        expect(gaps[2] > 3 && inks[2] < singleInk, "a dotted underline has gaps");
        expect(gaps[3] > 2 && inks[3] < singleInk && inks[3] > 0, "a dashed underline has gaps");

        // Strikethrough: across the spaces between two letters it is the only ink.
        Decorate strike = ^(NSMutableAttributedString *t) {
            [t addAttribute:NSStrikethroughStyleAttributeName value:[NSNumber numberWithInteger:1] range:NSMakeRange(1, 6)];
        };
        unsigned char *plain = draw(fragmentFor(@"H      H", nil, nil), YES);
        expect(count(plain, 1, 7, above0, above1, anyInk) == 0, "spaces draw nothing");
        free(plain);
        px = draw(fragmentFor(@"H      H", strike, nil), YES);
        expect(columns(px, 1, 7, above0, above1, anyInk) >= (int)(6 * cw) - 3, "a strikethrough spans the characters that have it");
        expect(count(px, 1, 7, below0, below1, anyInk) == 0, "above the baseline");
        expect(count(px, 1, 7, above0, baseline - (int)(CTFontGetXHeight((CTFontRef)f) / 2) - 3, anyInk) == 0 &&
               count(px, 1, 7, baseline - (int)(CTFontGetXHeight((CTFontRef)f) / 2) + 3, baseline, anyInk) == 0,
               "through the middle of the lower case letters");
        free(px);
        px = draw(fragmentFor(@"H      H", ^(NSMutableAttributedString *t) {
            strike(t);
            [t addAttribute:NSStrikethroughColorAttributeName value:rgb(1, 0, 0) range:NSMakeRange(1, 6)];
        }, nil), YES);
        expect(count(px, 1, 7, above0, above1, redInk) > 0, "a strikethrough colour attribute colours the strikethrough");
        free(px);
        px = draw(fragmentFor(@"H      H", nil, ^(NSTextLayoutManager *mgr, NSTextContentStorage *s) {
            [mgr setRenderingAttributes:@{ NSStrikethroughStyleAttributeName: [NSNumber numberWithInteger:1],
                                           NSForegroundColorAttributeName: rgb(0, 0, 1) } forTextRange:testRange(s, 1, 7)];
        }), YES);
        expect(columns(px, 1, 7, above0, above1, blueInk) >= (int)(6 * cw) - 3, "a rendering attribute strikethrough is drawn in the rendering foreground colour");
        free(px);
    }
    return failures ? 1 : 0;
}
