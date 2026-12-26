/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MarkupUI/MarkupUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MarkupUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: presence-only in Rung 4 probe; return NULL without modifying errno. */
MARKUPUI_EXPORT void *MUCropToolEnabled(void)
{
	return NULL;
}

MARKUPUI_EXPORT void *MUEncryptPrivateMetadata(void)
{
	return NULL;
}

static inline void MarkupUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MU_FWD_CLASS(Cls) \
	MARKUPUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MarkupUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MarkupUIForwardInvocation(self, inv); } \
	@end

MU_FWD_CLASS(MUCGPDFAnnotationAdaptor)
MU_FWD_CLASS(MUContentViewController)
MU_FWD_CLASS(MUImageDownsamplingUtilities)
MU_FWD_CLASS(MUImageReader)
MU_FWD_CLASS(MUImageView)
MU_FWD_CLASS(MUPDFViewBase)
MU_FWD_CLASS(MarkupViewController)

#undef MU_FWD_CLASS
