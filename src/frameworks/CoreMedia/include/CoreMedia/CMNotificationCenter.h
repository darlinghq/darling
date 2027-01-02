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

#ifndef _CMNOTIFICATIONCENTER_H_
#define _CMNOTIFICATIONCENTER_H_

#include <CoreMedia/CMBase.h>

// An in-process notification center. There is no public Apple header for it, so every signature below is
// reconstructed from the names the framework exports and the behaviour its clients need.

CF_IMPLICIT_BRIDGING_ENABLED

typedef struct CF_BRIDGED_TYPE(id) OpaqueCMNotificationCenter *CMNotificationCenterRef;

// GUESS: argument order and types of every function here; no public header or allowed source declares them.
typedef void (*CMNotificationCallback)(CMNotificationCenterRef center, const void *listener, CFStringRef name,
	const void *object, CFTypeRef payload);

CM_EXPORT CFTypeID CMNotificationCenterGetTypeID(void);
CM_EXPORT CMNotificationCenterRef CMNotificationCenterGetDefaultLocalCenter(void);
CM_EXPORT OSStatus CMNotificationCenterCreate(CFAllocatorRef allocator, CMNotificationCenterRef *centerOut);

// A listener is identified by (listener, callback, name, object). A NULL name or object matches any.
CM_EXPORT OSStatus CMNotificationCenterAddListener(CMNotificationCenterRef center, const void *listener,
	CMNotificationCallback callback, CFStringRef name, const void *object);
CM_EXPORT OSStatus CMNotificationCenterRemoveListener(CMNotificationCenterRef center, const void *listener,
	CMNotificationCallback callback, CFStringRef name, const void *object);

// Calls every matching callback on the calling thread before it returns. After RemoveListener returns, no other
// thread is still inside that listener's callback and it is not called again. Barrier returns once posts running
// on other threads have finished.
// Remove and Barrier wait on other threads' callbacks, so two threads that each call them from inside a callback the
// other waits on, or that call them while holding a lock a callback needs, deadlock; the real framework's
// behaviour here is unknown. A callback must not unwind out of Post.
CM_EXPORT OSStatus CMNotificationCenterPostNotification(CMNotificationCenterRef center, CFStringRef name,
	const void *object, CFTypeRef payload);

CM_EXPORT OSStatus CMNotificationCenterBarrier(CMNotificationCenterRef center);
CM_EXPORT OSStatus CMNotificationCenterRegisterForBarrierSupport(CMNotificationCenterRef center);
CM_EXPORT OSStatus CMNotificationCenterUnregisterForBarrierSupport(CMNotificationCenterRef center);

CF_IMPLICIT_BRIDGING_DISABLED

#endif
