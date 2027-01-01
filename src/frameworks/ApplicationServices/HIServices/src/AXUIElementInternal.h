/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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
#ifndef _AXUIELEMENTINTERNAL_H_
#define _AXUIELEMENTINTERNAL_H_

#include <HIServices/AXUIElement.h>
#include <CoreFoundation/CFRuntime.h>

struct __AXUIElement {
	CFRuntimeBase base;
	Boolean systemWide;
	pid_t pid;
	// The object in the process that the element stands for, by a number that only the process understands. 0 is the
	// application.
	uint64_t token;
	// With a token: which process it was that had the ID pid (its Mach audit token has this number too)
	UInt32 pidVersion;
	// Seconds to wait for an answer, 0 for the global timeout
	float timeout;
	CFTypeRef owner;
};

// The application itself for the token 0, whatever the version is
__attribute__((visibility("hidden"))) AXUIElementRef axElementCreate(pid_t pid, UInt32 pidVersion, uint64_t token);

// The timeout of requests to elements without one of their own, in seconds. 0 for the default.
__attribute__((visibility("hidden"))) extern float axGlobalTimeout;

#endif
