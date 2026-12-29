/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(CUIKIPendingReminderTracker)
DARLING_STUB_CLASS(CUIKIReminderDragProvider)
DARLING_STUB_CLASS(CUIKIReminderEditor)

// GUESS: the signature is not known. With no arguments and no result, a caller's arguments are ignored.
__attribute__((visibility("default"))) void CUIKITriggerReminderSync(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"CalendarUIKitInternal: there is no reminder sync to start");
	});
}
