/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// Highlight, underline and strikethrough of the selected words, as PDF markup annotations. Only public PDFKit messages
// are sent, looked up at run time: AnnotationKit does not link PDFKit, which loads it.
// Test: tests/src/annotationkit_markup.m

#import "AKInternal.h"

@interface NSObject (AKPDFKit)
- (id)document;
- (id)akController;
- (id)currentSelection;
- (void)clearSelection;
- (NSArray *)selectionsByLine;
- (NSArray *)pages;
- (NSRect)boundsForPage:(id)page;
- (void)addAnnotation:(id)annotation;
- (id)initWithBounds:(NSRect)bounds forType:(NSString *)type withProperties:(NSDictionary *)properties;
- (void)setColor:(NSColor *)color;
@end

@implementation AKController (Markup)

- (BOOL)_darlingMarkSelection:(NSString *)subtype
{
	id view = objc_loadWeak(&_pdfView);
	// the view may show another document by now
	if ([[view document] akController] != self)
		return NO;
	id selection = [view currentSelection];
	Class annotationClass = NSClassFromString(@"PDFAnnotation");
	// GUESS: the colors
	NSColor *color = [subtype isEqualToString:@"/Highlight"] ? [NSColor yellowColor] : [NSColor redColor];
	NSUInteger marked = 0;

	// one annotation for the part of each selected line
	for (id line in [selection selectionsByLine]) {
		for (id page in [line pages]) {
			NSRect bounds = [line boundsForPage:page];
			if (NSIsEmptyRect(bounds))
				continue;
			if (![page respondsToSelector:@selector(addAnnotation:)]
				|| ![annotationClass instancesRespondToSelector:@selector(initWithBounds:forType:withProperties:)]) {
				static BOOL logged;
				if (!logged)
					NSLog(@"AnnotationKit: this PDFKit cannot add annotations, nothing is marked");
				logged = YES;
				return NO;
			}
			id annotation = [[[annotationClass alloc] initWithBounds:bounds forType:subtype withProperties:nil] autorelease];
			if (annotation == nil)
				continue;
			[annotation setColor:color];
			[page addAnnotation:annotation];
			marked++;
		}
	}
	// GUESS: the selection goes away, so that the mark is seen
	if (marked > 0)
		[view clearSelection];
	return marked > 0;
}

@end
