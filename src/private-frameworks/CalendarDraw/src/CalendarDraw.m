/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarDraw/CalendarDraw.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarDraw.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void CalendarDrawForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARDRAW_FWD_CLASS(Cls) \
	CALENDARDRAW_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarDrawForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarDrawForwardInvocation(self, inv); } \
	@end

CALENDARDRAW_FWD_CLASS(CalDrawColorKey)
CALENDARDRAW_FWD_CLASS(CalDrawColorUtils)
CALENDARDRAW_FWD_CLASS(CalDrawImageCache)
CALENDARDRAW_FWD_CLASS(CalDrawImageRendering)
CALENDARDRAW_FWD_CLASS(CalDrawLogSubsystem)
CALENDARDRAW_FWD_CLASS(CalDrawOccurrence)
CALENDARDRAW_FWD_CLASS(CalDrawOccurrenceColor)
CALENDARDRAW_FWD_CLASS(CalDrawOccurrenceColorImage)
CALENDARDRAW_FWD_CLASS(CalDrawTileOptions)
CALENDARDRAW_FWD_CLASS(CalDrawMonthOccurrence)

#undef CALENDARDRAW_FWD_CLASS
