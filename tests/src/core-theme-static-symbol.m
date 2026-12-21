// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

@interface NSObject (SymbolTest)
- (instancetype)initWithData:(NSData *)data error:(NSError **)error;
- (NSUInteger)numberOfVectorGlyphs;
- (float)templateVersion;
- (BOOL)canDrawWithWeight:(NSInteger)weight size:(NSInteger)size;
- (CGSize)canvasSizeForWeight:(NSInteger)weight size:(NSInteger)size;
- (CGFloat)baselineForVectorGlyphWithWeight:(NSInteger)weight size:(NSInteger)size;
- (const void *)vectorGlyphWithWeight:(NSInteger)weight size:(NSInteger)size error:(NSError **)error;
@end

static id symbol(Class reader, NSString *regular, NSString *smallCapline, NSError **error)
{
	NSString *svg = [NSString stringWithFormat:
		@"<svg xmlns='http://www.w3.org/2000/svg' width='120' height='100' viewBox='0 0 120 100'>"
		"<g id='Notes'><text id='template-version'>Template v.3.0</text></g>"
		"<g id='Guides'><line id='Baseline-S' x1='0' x2='120' y1='70' y2='70'/>%@"
		"<line id='Baseline-L' x1='0' x2='120' y1='70' y2='70'/>"
		"<line id='Capline-L' x1='0' x2='120' y1='20' y2='20'/>"
		"<line id='Baseline-M' x1='0' x2='120' y1='70' y2='70'/>"
		"<line id='Capline-M' x1='0' x2='120' y1='20' y2='20'/>"
		"<line id='left-margin-Regular-M' x1='6' x2='6' y1='16' y2='74'/>"
		"<line id='right-margin-Regular-M' x1='64' x2='64' y1='16' y2='74'/></g>"
		"<g id='Symbols'>%@<g id='Bold-M'><path d='M8 62 L42 15 L58 60 Z'/></g></g></svg>",
		smallCapline, regular];
	return [[reader alloc] initWithData:[svg dataUsingEncoding:NSUTF8StringEncoding] error:error];
}

static BOOL closeEnough(CGFloat actual, double expected)
{
	return fabs((double)actual - expected) < 0.0001;
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/CoreThemeDefinition.framework/Versions/A/CoreThemeDefinition",
			RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 1;
		}
		Class reader = NSClassFromString(@"TDVectorGlyphReader");
		NSError *error = nil;
		NSString *regularPath = @"<g id='Regular-M' transform='translate(4 0)'>"
			"<path d='M10 60 L34 24 L55 59 L32 53 Z'/></g>";
		NSString *smallCapline = @"<line id='Capline-S' x1='0' x2='120' y1='20' y2='20'/>";
		id glyph = symbol(reader, regularPath, smallCapline, &error);
		if (!glyph || [glyph numberOfVectorGlyphs] != 2 || [glyph templateVersion] != 3 ||
		    ![glyph canDrawWithWeight:4 size:2] || ![glyph canDrawWithWeight:7 size:2] ||
		    [glyph canDrawWithWeight:5 size:2] || ![glyph vectorGlyphWithWeight:4 size:2 error:NULL]) {
			NSLog(@"Invalid static glyph set: %@", error);
			return 1;
		}
		CGSize regular = [glyph canvasSizeForWeight:4 size:2];
		CGSize bold = [glyph canvasSizeForWeight:7 size:2];
		if (!closeEnough(regular.width, 8.23944) || !closeEnough(regular.height, 6.59155) ||
		    !closeEnough(bold.width, 9.15493) || !closeEnough(bold.height, 8.60563) ||
		    !closeEnough([glyph baselineForVectorGlyphWithWeight:4 size:2], -1.83099)) {
			fprintf(stderr, "Incorrect static symbol geometry\n");
			return 1;
		}
		if (symbol(reader, @"", smallCapline, &error) || error.code != 1023 ||
		    ![error.domain isEqualToString:@"com.apple.CoreThemeDefinition.ErrorDomain"]) {
			NSLog(@"Expected missing regular-medium glyph error: %@", error);
			return 1;
		}
		if (symbol(reader, regularPath, @"", &error) || error.code != 1017 ||
		    ![error.domain isEqualToString:@"com.apple.CoreThemeDefinition.ErrorDomain"]) {
			NSLog(@"Expected missing capline error: %@", error);
			return 1;
		}
		puts("PASS: CoreThemeDefinition static SVG glyph variants and geometry");
	}
	return 0;
}
