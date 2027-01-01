/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarDatabase/CalendarDatabase.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarDatabase.m must be compiled with MRC (-fno-objc-arc)"
#endif

CALENDARDATABASE_EXPORT NSString * const EKCalendarItemProperty_attendeesRaw = @"attendeesRaw";
CALENDARDATABASE_EXPORT NSString * const EKCalendarItemProperty_calendar = @"calendar";
CALENDARDATABASE_EXPORT NSString * const EKCalendarProperty_colorStringRaw = @"colorStringRaw";

/* Rung 4: values from a guest probe (see PROVENANCE.md). GUESS: const and the exact type. */
CALENDARDATABASE_EXPORT const int kDefaultLocalStoreFlags = 0x10000001;
CALENDARDATABASE_EXPORT const int kDefaultLocalStoreFlags2 = 0x8082;

static inline void CalendarDatabaseForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARDATABASE_FWD_CLASS(Cls) \
	CALENDARDATABASE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarDatabaseForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarDatabaseForwardInvocation(self, inv); } \
	@end

CALENDARDATABASE_FWD_CLASS(CDBPreferences)

#undef CALENDARDATABASE_FWD_CLASS
