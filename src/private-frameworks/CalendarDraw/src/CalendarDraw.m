/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarDraw/CalendarDraw.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarDraw.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define CALENDARDRAW_STUB_FN(fn) CALENDARDRAW_EXPORT void *fn(void) { return NULL; }
CALENDARDRAW_STUB_FN(CalCGColorConvertToRGBCopy)
CALENDARDRAW_STUB_FN(CalCGColorSpaceGetRGB)
CALENDARDRAW_STUB_FN(CalUICurrentContext)
CALENDARDRAW_STUB_FN(CalUIImageScaleForUserRect)
CALENDARDRAW_STUB_FN(CalUIUseiPadStyle)
CALENDARDRAW_STUB_FN(CalendarTileGetTentativeDotColor)
CALENDARDRAW_STUB_FN(CalendarUIBundle)
CALENDARDRAW_STUB_FN(CreateBackgroundImage)
CALENDARDRAW_STUB_FN(CreateCalendarDotImageInContext)
CALENDARDRAW_STUB_FN(GetRGBAComponents)
CALENDARDRAW_STUB_FN(colorNeedsTransform)
#undef CALENDARDRAW_STUB_FN

/* GUESS from the name: signature, and the small system font size as the value. */
CALENDARDRAW_EXPORT CGFloat CalUICalendarOccurrenceItemDefaultFontSize(void) { return 11; }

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
