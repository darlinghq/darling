/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFView.h>
#import <objc/runtime.h>
#include <dlfcn.h>

// None of this is in the public headers. Observed on macOS 26.7.3: -[PDFDocument akController] is nil until
// +[PDFView EnableAnnotationKit] was called and a view was given the document. It is then the same AKController a
// second later, and the document still has one after the view gave it up
// (https://github.com/cristim/darling/actions/runs/51979310697). Its currentPageIndex follows the view
// (https://github.com/cristim/darling/actions/runs/51984602547).
// Test: tests/src/annotationkit_controller.m

static BOOL sAnnotationKitEnabled;
static char sControllerKey;

// What Darling's AnnotationKit offers for this.
@interface NSObject (DarlingAnnotationController)
- (void)_darlingSetPageCount:(NSUInteger)count;
- (void)_darlingSetCurrentPageIndex:(NSUInteger)index;
- (void)_darlingSetPDFView:(PDFView *)view;
@end

// AnnotationKit is a private framework that may be absent; nil then.
static Class controllerClass(void)
{
	static Class cls;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		const char *error = NULL;
		if (dlopen("/System/Library/PrivateFrameworks/AnnotationKit.framework/AnnotationKit", RTLD_LAZY) == NULL)
			error = dlerror();
		cls = NSClassFromString(@"AKController");
		if (![cls instancesRespondToSelector:@selector(_darlingSetPageCount:)]) {
			NSLog(@"PDFKit: Darling's AnnotationKit is not there, documents get no annotation controller (%s)",
				error ?: "no dlopen error");
			cls = Nil;
		}
	});
	return cls;
}

@implementation PDFView (DarlingAnnotationKit)

+ (void)EnableAnnotationKit
{
	sAnnotationKitEnabled = YES;
}

// Makes the document's controller if it has none, and tells it the pages and the page shown.
- (void)_darlingSyncAnnotationController
{
	// first, so that a subclass gets no call of -document it would not get otherwise
	if (!sAnnotationKitEnabled)
		return;
	PDFDocument *document = [self document];
	if (document == nil)
		return;
	id controller = objc_getAssociatedObject(document, &sControllerKey);
	if (controller == nil) {
		controller = [[[controllerClass() alloc] init] autorelease];
		if (controller == nil)
			return;
		objc_setAssociatedObject(document, &sControllerKey, controller, OBJC_ASSOCIATION_RETAIN);
	}
	[controller _darlingSetPageCount:[document pageCount]];
	// where its markup tools find the selection
	if ([controller respondsToSelector:@selector(_darlingSetPDFView:)])
		[controller _darlingSetPDFView:self];
	PDFPage *page = [self currentPage];
	if (page != nil) {
		NSUInteger index = [document indexForPage:page];
		if (index != NSNotFound)
			[controller _darlingSetCurrentPageIndex:index];
	}
}

@end

@implementation PDFDocument (DarlingAnnotationKit)

- (id)akController
{
	return objc_getAssociatedObject(self, &sControllerKey);
}

// Stub: Darling's controller does nothing that a delegate would be asked about.
- (void)setPDFAKControllerDelegate:(id)delegate
{
	(void)delegate;
}

@end
