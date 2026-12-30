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
// Private to Darling: how AppKit answers the accessibility requests of other processes (the functions of AXUIElement.h).
// These names are Darling's own. They are not part of HIServices.h and applications must not use them.
#ifndef _HISERVICES_AXSERVER_H_
#define _HISERVICES_AXSERVER_H_

#include <CoreFoundation/CoreFoundation.h>
#include <HIServices/AXError.h>
#include <HIServices/AXUIElement.h>

CF_EXTERN_C_BEGIN

// The object of this process that a request is for. 0 is the application. A token is never used again for another object.
typedef uint64_t AXServerToken;

// All have to be set. Requests of other processes are answered on the main thread, those of this process on the thread
// that makes them. A result is a new reference; it is only used with kAXErrorSuccess. No value for an attribute is
// kAXErrorNoValue or a NULL value. Exceptions must not leave them.
//
// Everything in a request can be made up by a hostile process. The functions have to check
// - the token: kAXErrorInvalidUIElement if it was never given out or its object is gone;
// - the names and the class of a value or parameter;
// - numbers, which can be NaN or infinite, also in an AXValue, and ranges, which can be negative or too large.
// HIServices only checks that index and maxValues are not negative and have a sum that does not overflow, and that x and
// y are finite. Nothing says who asks, and the user was not asked.
typedef struct {
	AXError (*copyAttributeNames)(AXServerToken token, CFArrayRef *names);
	AXError (*copyAttributeValue)(AXServerToken token, CFStringRef attribute, CFTypeRef *value);
	AXError (*getAttributeValueCount)(AXServerToken token, CFStringRef attribute, CFIndex *count);
	AXError (*copyAttributeValues)(AXServerToken token, CFStringRef attribute, CFIndex index, CFIndex maxValues,
		CFArrayRef *values);
	AXError (*isAttributeSettable)(AXServerToken token, CFStringRef attribute, Boolean *settable);
	AXError (*setAttributeValue)(AXServerToken token, CFStringRef attribute, CFTypeRef value);
	AXError (*copyParameterizedAttributeNames)(AXServerToken token, CFArrayRef *names);
	AXError (*copyParameterizedAttributeValue)(AXServerToken token, CFStringRef attribute, CFTypeRef parameter,
		CFTypeRef *value);
	AXError (*copyActionNames)(AXServerToken token, CFArrayRef *names);
	AXError (*copyActionDescription)(AXServerToken token, CFStringRef action, CFStringRef *description);
	AXError (*performAction)(AXServerToken token, CFStringRef action);
	// The position is relative to the top left corner of the main screen
	AXError (*copyElementAtPosition)(AXServerToken token, float x, float y, AXUIElementRef *element);
} AXServerCallbacks;

// Starts to answer requests from the main run loop, in its common modes. Once in a process; the table has to stay.
CF_EXPORT AXError AXServerStart(const AXServerCallbacks *callbacks);

// An element of this process, after AXServerStart
CF_EXPORT AXUIElementRef AXServerCreateElement(AXServerToken token);
// False if the element is not one of this process
CF_EXPORT Boolean AXServerGetToken(AXUIElementRef element, AXServerToken *token);

// Providers with disjoint tokens can share the per-process accessibility port. The two highest bits of a token say whose it
// is: neither is set for the provider of AXServerStart, and one of them for each of the others.
#define kAXServerAlternateTokenBit (UINT64_C(1) << 63)
#define kAXServerSecondAlternateTokenBit (UINT64_C(1) << 62)
CF_EXPORT AXError AXServerStartAlternate(const AXServerCallbacks *callbacks, AXServerToken tokenBit);
CF_EXPORT AXUIElementRef AXServerCreateElementWithOwner(AXServerToken token, CFTypeRef owner);
CF_EXPORT void AXServerPostNotification(AXUIElementRef element, CFStringRef notification);
// The user info is kept until the observer reads it. Its values are of the types that an attribute can have, and its
// elements are made with AXServerCreateElement, without an owner.
CF_EXPORT void AXServerPostNotificationWithUserInfo(AXUIElementRef element, CFStringRef notification,
	CFDictionaryRef userInfo);
// Whether anybody waits for the notification, from any element. Without observers it takes no lock.
CF_EXPORT Boolean AXServerIsObserved(CFStringRef notification);
// The element is gone: posts AXUIElementDestroyed for it and forgets who observes it
CF_EXPORT void AXServerElementDestroyed(AXServerToken token);

CF_EXTERN_C_END

#endif
