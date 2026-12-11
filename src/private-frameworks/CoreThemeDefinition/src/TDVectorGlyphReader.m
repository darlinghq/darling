// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import <CoreSVG/DarlingSVGSupport.h>
#import <Foundation/Foundation.h>
#include <math.h>

static NSString *const SymbolErrorDomain = @"com.apple.CoreThemeDefinition.ErrorDomain";
static const CGFloat SymbolPointSize = 13;

static void symbolError(NSError **error, NSInteger code, NSString *description)
{
	if (error) {
		*error = [NSError errorWithDomain:SymbolErrorDomain code:code
			userInfo:@{NSLocalizedDescriptionKey: description}];
	}
}

static NSString *attribute(NSXMLElement *element, NSString *name)
{
	return [[element attributeForName:name] stringValue];
}

static NSXMLElement *elementWithID(NSXMLElement *parent, NSString *identifier)
{
	for (NSXMLNode *child in parent.children) {
		if (child.kind == NSXMLElementKind &&
		    [attribute((NSXMLElement *)child, @"id") isEqualToString:identifier]) {
			return (NSXMLElement *)child;
		}
	}
	return nil;
}

static void setAttribute(NSXMLElement *element, NSString *name, NSString *value)
{
	NSXMLNode *existing = [element attributeForName:name];
	if (existing) {
		existing.stringValue = value;
	} else {
		[element addAttribute:[NSXMLNode attributeWithName:name stringValue:value]];
	}
}

static double coordinate(NSXMLElement *element, NSString *key)
{
	NSString *value = attribute(element, key);
	if (!value) {
		return NAN;
	}
	NSScanner *scanner = [NSScanner scannerWithString:value];
	double number;
	return [scanner scanDouble:&number] && scanner.isAtEnd ? number : NAN;
}

static NSArray<NSString *> *weights(void)
{
	return @[@"Ultralight", @"Thin", @"Light", @"Regular", @"Medium", @"Semibold", @"Bold", @"Heavy", @"Black"];
}

static NSString *const Sizes[] = {@"S", @"M", @"L"};
enum { SymbolSizeCount = sizeof(Sizes) / sizeof(Sizes[0]) };

static BOOL hasMargins(NSXMLElement *guides, NSString *variant)
{
	return elementWithID(guides, [@"left-margin-" stringByAppendingString:variant]) &&
		elementWithID(guides, [@"right-margin-" stringByAppendingString:variant]);
}

// Give librsvg a 1:1 viewport so measured layer bounds and SVG guide coordinates
// are in the same units even when the source's viewBox has a different origin.
static void normalizeViewport(NSXMLElement *root)
{
	NSString *viewBox = attribute(root, @"viewBox");
	if (!viewBox) {
		return;
	}
	NSScanner *scanner = [NSScanner scannerWithString:viewBox];
	NSMutableCharacterSet *separators = [[NSCharacterSet whitespaceAndNewlineCharacterSet] mutableCopy];
	[separators addCharactersInString:@","];
	scanner.charactersToBeSkipped = separators;
	double x, y, width, height;
	if ([scanner scanDouble:&x] && [scanner scanDouble:&y] &&
	    [scanner scanDouble:&width] && [scanner scanDouble:&height] &&
	    isfinite(width) && isfinite(height) && width > 0 && height > 0) {
		setAttribute(root, @"width", [NSString stringWithFormat:@"%.17g", width]);
		setAttribute(root, @"height", [NSString stringWithFormat:@"%.17g", height]);
		[root removeAttributeForName:@"viewBox"];
	}
}

@interface TDStaticGlyph : NSObject {
@public
	CGSVGDocumentRef document;
	CGFloat baseline;
	CGFloat capHeight;
}
@end

@implementation TDStaticGlyph
- (void)dealloc
{
	CGSVGDocumentRelease(document);
}
@end

static TDStaticGlyph *makeGlyph(NSXMLDocument *source, NSString *variant, CGRect bounds,
	CGFloat baselineGuide, CGFloat caplineGuide)
{
	// Native static templates normalize the capline-to-baseline distance to
	// the 13-point reference face, rounding the source em to a whole unit.
	const CGFloat cap = baselineGuide - caplineGuide;
	const CGFloat sourceEm = round(cap * 1.419);
	if (CGRectIsNull(bounds) || CGRectIsEmpty(bounds) || !isfinite(sourceEm) || sourceEm <= 0) {
		return nil;
	}
	const CGFloat scale = SymbolPointSize / sourceEm;
	NSXMLElement *root = (NSXMLElement *)[source.rootElement copy];
	NSXMLElement *symbols = elementWithID(root, @"Symbols");
	for (NSXMLNode *child in [symbols.children copy]) {
		if (child.kind == NSXMLElementKind &&
		    ![attribute((NSXMLElement *)child, @"id") isEqualToString:variant]) {
			[child detach];
		}
	}
	[elementWithID(root, @"Guides") detach];
	[elementWithID(root, @"Notes") detach];
	[elementWithID(root, @"artboard") detach];
	setAttribute(root, @"viewBox", [NSString stringWithFormat:@"%.17g %.17g %.17g %.17g",
		(double)bounds.origin.x, (double)bounds.origin.y, (double)bounds.size.width, (double)bounds.size.height]);
	setAttribute(root, @"width", [NSString stringWithFormat:@"%.17g", (double)(bounds.size.width * scale)]);
	setAttribute(root, @"height", [NSString stringWithFormat:@"%.17g", (double)(bounds.size.height * scale)]);
	NSData *data = [[[NSXMLDocument alloc] initWithRootElement:root] XMLData];
	CGSVGDocumentRef document = CGSVGDocumentCreateFromData((__bridge CFDataRef)data, NULL);
	if (!document) {
		return nil;
	}
	TDStaticGlyph *glyph = [TDStaticGlyph new];
	glyph->document = document;
	glyph->baseline = (CGRectGetMaxY(bounds) - baselineGuide) * scale;
	glyph->capHeight = cap * scale;
	return glyph;
}

@interface TDVectorGlyphReader : NSObject {
	NSDictionary<NSNumber *, TDStaticGlyph *> *_glyphs;
	float _templateVersion;
}
@end

@implementation TDVectorGlyphReader

+ (instancetype)vectorGlyphReaderWithURL:(NSURL *)url error:(NSError **)error
{
	return [[self alloc] initWithURL:url error:error];
}

+ (instancetype)vectorGlyphReaderWithURL:(NSURL *)url platform:(NSInteger)platform error:(NSError **)error
{
	return [[self alloc] initWithURL:url platform:platform error:error];
}

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error
{
	return [self initWithURL:url platform:0 error:error];
}

- (instancetype)initWithURL:(NSURL *)url platform:(NSInteger)platform error:(NSError **)error
{
	NSData *data = [NSData dataWithContentsOfURL:url options:0 error:error];
	if (!data) {
		return nil;
	}
	return [self initWithData:data platform:platform error:error];
}

- (instancetype)initWithData:(NSData *)data error:(NSError **)error
{
	return [self initWithData:data platform:0 error:error];
}

- (instancetype)initWithData:(NSData *)data platform:(NSInteger)platform error:(NSError **)error
{
	(void)platform;
	self = [super init];
	if (!self) {
		return nil;
	}

	NSXMLDocument *source = [[NSXMLDocument alloc] initWithData:data
		options:NSXMLNodeLoadExternalEntitiesNever | NSXMLNodePreserveWhitespace error:NULL];
	NSXMLElement *root = source.rootElement;
	if (![root.localName isEqualToString:@"svg"]) {
		symbolError(error, 1011, @"Unable to parse SVG data");
		return nil;
	}
	NSXMLElement *symbols = elementWithID(root, @"Symbols");
	if (!elementWithID(symbols, @"Regular-M")) {
		symbolError(error, 1023, @"The symbol needs a Regular-M glyph");
		return nil;
	}
	NSXMLElement *guides = elementWithID(root, @"Guides");
	if (!hasMargins(guides, @"Regular-M") && !hasMargins(guides, @"Regular-S")) {
		symbolError(error, 1019, @"The symbol needs Regular-M or Regular-S margin guides");
		return nil;
	}
	CGFloat baselines[SymbolSizeCount], caplines[SymbolSizeCount];
	for (NSUInteger size = 0; size < SymbolSizeCount; ++size) {
		NSString *baselineID = [@"Baseline-" stringByAppendingString:Sizes[size]];
		NSString *caplineID = [@"Capline-" stringByAppendingString:Sizes[size]];
		baselines[size] = coordinate(elementWithID(guides, baselineID), @"y1");
		caplines[size] = coordinate(elementWithID(guides, caplineID), @"y1");
		if (!isfinite(baselines[size])) {
			symbolError(error, 1016, [NSString stringWithFormat:@"Missing symbol guide %@", baselineID]);
			return nil;
		}
		if (!isfinite(caplines[size])) {
			symbolError(error, 1017, [NSString stringWithFormat:@"Missing symbol guide %@", caplineID]);
			return nil;
		}
	}
	NSXMLElement *notes = elementWithID(root, @"Notes");
	NSString *version = elementWithID(notes, @"template-version").stringValue;
	NSRange marker = [version rangeOfString:@"v."];
	if (version && marker.location != NSNotFound) {
		_templateVersion = [[version substringFromIndex:NSMaxRange(marker)] floatValue];
	}

	normalizeViewport(root);
	CGSVGDocumentRef geometry = CGSVGDocumentCreateFromData((__bridge CFDataRef)source.XMLData, NULL);
	if (!geometry) {
		symbolError(error, 1011, @"Unable to parse SVG data");
		return nil;
	}
	NSMutableDictionary *glyphs = [NSMutableDictionary dictionary];
	NSArray<NSString *> *names = weights();
	for (NSUInteger size = 0; size < SymbolSizeCount; ++size) {
		for (NSUInteger weight = 0; weight < names.count; ++weight) {
			NSString *variant = [NSString stringWithFormat:@"%@-%@", names[weight], Sizes[size]];
			if (!elementWithID(symbols, variant)) {
				continue;
			}
			NSString *fragment = [@"#" stringByAppendingString:variant];
			CGRect bounds = DarlingSVGDocumentGetLayerBounds(geometry, fragment.UTF8String);
			TDStaticGlyph *glyph = makeGlyph(source, variant, bounds, baselines[size], caplines[size]);
			if (glyph) {
				glyphs[@((weight + 1) * 10 + size + 1)] = glyph;
			}
		}
	}
	CGSVGDocumentRelease(geometry);
	if (!glyphs[@42]) {
		symbolError(error, 1023, @"The symbol needs a drawable Regular-M glyph");
		return nil;
	}
	_glyphs = [glyphs copy];
	return self;
}

- (TDStaticGlyph *)glyphForWeight:(NSInteger)weight size:(NSInteger)size
{
	if (weight < 1 || weight > 9 || size < 1 || size > 3) {
		return nil;
	}
	return _glyphs[@(weight * 10 + size)];
}

- (NSUInteger)numberOfVectorGlyphs { return _glyphs.count; }
- (float)templateVersion { return _templateVersion; }
- (CGFloat)defaultPointSize { return SymbolPointSize; }
- (CGFloat)scale { return 0; }
- (CGSize)referenceCanvasSize { return CGSizeZero; }

- (CGSVGDocumentRef)vectorGlyphWithWeight:(NSInteger)weight size:(NSInteger)size error:(NSError **)error
{
	TDStaticGlyph *glyph = [self glyphForWeight:weight size:size];
	if (!glyph) {
		symbolError(error, 1023, @"The requested symbol variant is unavailable");
		return NULL;
	}
	return glyph->document;
}

- (BOOL)canDrawWithWeight:(NSInteger)weight size:(NSInteger)size
{
	return [self glyphForWeight:weight size:size] != nil;
}

- (CGSize)canvasSizeForWeight:(NSInteger)weight size:(NSInteger)size
{
	return CGSVGDocumentGetCanvasSize([self vectorGlyphWithWeight:weight size:size error:NULL]);
}

- (CGFloat)baselineForVectorGlyphWithWeight:(NSInteger)weight size:(NSInteger)size
{
	TDStaticGlyph *glyph = [self glyphForWeight:weight size:size];
	return glyph ? glyph->baseline : 0;
}

- (CGFloat)capHeightForVectorGlyphWithWeight:(NSInteger)weight size:(NSInteger)size
{
	TDStaticGlyph *glyph = [self glyphForWeight:weight size:size];
	return glyph ? glyph->capHeight : 0;
}

- (BOOL)containsWideGamutContent
{
	for (TDStaticGlyph *glyph in _glyphs.objectEnumerator) {
		if (CGSVGDocumentContainsWideGamutContent(glyph->document)) {
			return YES;
		}
	}
	return NO;
}
@end
