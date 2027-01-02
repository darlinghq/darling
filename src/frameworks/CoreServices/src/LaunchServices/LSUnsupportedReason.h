/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// What the user is told when Launch Services refuses an application with kLSExecutableIncorrectFormat because it
// only has code for Intel Macs. One text for the Finder, open and the host desktop's menu entries.

#ifndef _LS_UNSUPPORTED_REASON_H_
#define _LS_UNSUPPORTED_REASON_H_

#import <Foundation/Foundation.h>
#include <darling/commpage_caps.h>
#include <dlfcn.h>

static inline NSString* ls_unsupported_title(NSString* name)
{
	return [NSString stringWithFormat:@"You can’t open the application “%@” because it is not supported on this computer.",
		name];
}

static inline NSString* ls_unsupported_reason(void)
{
	NSString* reason = @"It only contains code for Intel Macs, and Darling cannot run that on this computer. "
		@"Look for a version for Apple silicon (arm64).";
#if defined(__arm64__)
	if (*(const volatile uint8_t*) DARLING_COMMPAGE_ARM64_GUESTS_ADDRESS & DARLING_COMMPAGE_ARM64_SMALL_ADDRESS_SPACE)
		reason = [reason stringByAppendingString:@" 64-bit Intel programs need a Linux kernel with a larger address "
			@"space (CONFIG_ARM64_VA_BITS_48=y)."];
#endif
	return reason;
}

#ifdef LS_UNSUPPORTED_ALERT
#import <AppKit/NSAlert.h>
#import <AppKit/NSApplication.h>

// For a process that may have no terminal. AppKit is loaded only for this; a build without it shows nothing.
static inline void ls_show_unsupported_alert(NSString* name)
{
	if (dlopen("/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit", RTLD_NOW) == NULL)
		return;
	NSApplication* application = [NSClassFromString(@"NSApplication") sharedApplication];
	NSAlert* alert = [[[NSClassFromString(@"NSAlert") alloc] init] autorelease];
	alert.messageText = ls_unsupported_title(name);
	alert.informativeText = ls_unsupported_reason();
	[application activateIgnoringOtherApps:YES];
	[alert runModal];
}
#endif

#endif
