// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <UIKit/UIKit.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

#pragma mark Sizes

EXPORT const CGFloat kMUPlaceHorizontalMarginSpacing = 20;
EXPORT const CGFloat kMUPlacePlatterPadding = 16;
EXPORT const CGFloat kMUPlaceSystemSpacing = 8;
EXPORT const CGFloat MUBendableGrabberViewDefaultHeight = 5;
EXPORT const CGFloat MUBendableGrabberViewDefaultMaximumAngle = 0.31830988618379069; // 1 / pi
EXPORT const CGFloat MUBendableGrabberViewDefaultWidth = 56;
EXPORT const CGSize kRichPreviewSnapshotSize = { 300, 300 };

// What the argument means is not known.
EXPORT CGFloat kMUPlaceHorizontalStackSpacing(BOOL wide)
{
	return wide ? 10 : 8;
}

EXPORT CGFloat MUPlaceSectionHeaderLeadingSpacingForInitialOffset(CGFloat offset)
{
	return offset + 4;
}

EXPORT CGFloat MUPlacePlatterCornerRadius(id<UITraitEnvironment> environment)
{
	switch ([[environment traitCollection] userInterfaceIdiom]) {
		case 3: return 10; // CarPlay
		case 5: return 12 / 0.77; // Mac, where the interface of an iPad is scaled by 0.77
		case 6: return 16; // Vision
		default: return 26;
	}
}

#pragma mark Fonts

// Semibold
EXPORT UIFont *MUPlaceSectionHeaderFont(void)
{
	return [UIFont systemFontOfSize:[[UIFont preferredFontForTextStyle:UIFontTextStyleTitle3] pointSize] weight:0.3];
}

EXPORT UIFont *MUPlaceSectionHeaderAccessoryButtonFont(void)
{
	return [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
}

#pragma mark HTML

static NSString *escaped(NSString *text)
{
	static NSString *const replacements[][2] = { { @"&", @"&amp;" }, { @"<", @"&lt;" }, { @">", @"&gt;" }, { @"\"", @"&quot;" }, { @"'", @"&#39;" },
		{ @"\u2014", @"&mdash;" } };
	for (size_t i = 0; i < sizeof(replacements) / sizeof(replacements[0]); i++)
		text = [text stringByReplacingOccurrencesOfString:replacements[i][0] withString:replacements[i][1]];
	return [[text componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]] componentsJoinedByString:@"<br>"];
}

EXPORT NSString *HTMLStringForURLWithLabel(NSURL *url, NSString *label)
{
	return [NSString stringWithFormat:@"<a href=\"%@\">%@</a>", [url absoluteString], escaped(label ?: @"Show on the map")];
}

EXPORT NSString *HTMLBodyWrapperStringWithFormat(NSString *format, ...)
{
	va_list arguments;
	va_start(arguments, format);
	NSString *body = [[[NSString alloc] initWithFormat:format arguments:arguments] autorelease];
	va_end(arguments);
	return [NSString stringWithFormat:@"<html><head><meta charset=\"utf-8\" /></head><body>%@</body></html>", body];
}

#pragma mark Notifications

EXPORT void MURegisterForButtonShapeEnablementChanges(id observer, SEL selector)
{
	[[NSNotificationCenter defaultCenter] addObserver:observer selector:selector
		name:UIAccessibilityButtonShapesEnabledStatusDidChangeNotification object:nil];
}

#pragma mark Stubs

// They need photos, map items or images of other frameworks. Of their results only one is known: with a load handler and no
// placeholder, imageWithPlaceholderAndLoadHandler returns an LPImage on macOS.
#define STUB(name) EXPORT id name(void) { NSLog(@"MapsUI: %s is a stub", #name); return nil; }

STUB(HTMLStringForPhoto)
STUB(MUHTMLStringForAnnotatedSnapshotImageWithMapItems)
STUB(annotatedSnapshotImageWithMapItems)
STUB(imageWithPlaceholderAndLoadHandler)
