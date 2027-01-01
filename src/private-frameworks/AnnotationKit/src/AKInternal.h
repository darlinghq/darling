/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AnnotationKit/AnnotationKit.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

#if __has_feature(objc_arc)
#error "AnnotationKit must be compiled with MRC (-fno-objc-arc)"
#endif

// The control that marks the selected words, and the tags of its three commands. Only the first was recorded on
// macOS; the other two are Darling's own.
enum { kAKHighlightTag = 764050, kAKUnderlineTag = 764051, kAKStrikeOutTag = 764052 };

@interface AKController (Darling)
// The PDF view that shows the controller's document, kept weakly. PDFKit sets it.
- (void)_darlingSetPDFView:(id)view;
// Marks the view's selection with annotations of a PDF subtype. NO when nothing was marked.
- (BOOL)_darlingMarkSelection:(NSString *)subtype;
@end

// Answers every selector the class does not implement with a logged zero result.
#define AK_FORWARDS_UNKNOWN_SELECTORS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		return [super methodSignatureForSelector:s] ?: DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		return [super methodSignatureForSelector:s] ?: DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }
