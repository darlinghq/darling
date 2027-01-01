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
// The requests of AXUIElement.h
#include "AXTransport.h"
#include "AXUIElementInternal.h"
#include <HIServices/AXValue.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>

// The result, if there is one, is only stored on success.
static AXError request(AXUIElementRef element, AXOperation operation, CFStringRef name, CFTypeRef argument,
	void *result)
{
	CFTypeRef value;
	const AXError error = axRequest(element, operation, name, argument, &value);
	if (error == kAXErrorSuccess && result != NULL)
		*(CFTypeRef *) result = value;
	return error;
}

AXError AXUIElementCopyAttributeNames(AXUIElementRef element, CFArrayRef *names)
{
	if (element == NULL || names == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationAttributeNames, NULL, NULL, names);
}

AXError AXUIElementCopyAttributeValue(AXUIElementRef element, CFStringRef attribute, CFTypeRef *value)
{
	if (element == NULL || attribute == NULL || value == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationAttributeValue, attribute, NULL, value);
}

AXError AXUIElementGetAttributeValueCount(AXUIElementRef element, CFStringRef attribute, CFIndex *count)
{
	CFTypeRef number;
	if (element == NULL || attribute == NULL || count == NULL)
		return kAXErrorIllegalArgument;
	const AXError error = request(element, kAXOperationAttributeValueCount, attribute, NULL, &number);
	if (error == kAXErrorSuccess) {
		CFNumberGetValue(number, kCFNumberCFIndexType, count);
		CFRelease(number);
	}
	return error;
}

AXError AXUIElementCopyAttributeValues(AXUIElementRef element, CFStringRef attribute, CFIndex index,
	CFIndex maxValues, CFArrayRef *values)
{
	if (element == NULL || attribute == NULL || index < 0 || maxValues < 0 || values == NULL)
		return kAXErrorIllegalArgument;
	// The process can have 32-bit integers. An answer never has as many values.
	const CFRange range = { index, maxValues < INT32_MAX ? maxValues : INT32_MAX };
	AXValueRef argument = AXValueCreate(kAXValueTypeCFRange, &range);
	const AXError error = request(element, kAXOperationAttributeValues, attribute, argument, values);
	CFRelease(argument);
	return error;
}

AXError AXUIElementCopyMultipleAttributeValues(AXUIElementRef element, CFArrayRef attributes,
	AXCopyMultipleAttributeOptions options, CFArrayRef *values)
{
	if (element == NULL || attributes == NULL || CFArrayGetCount(attributes) == 0 || values == NULL)
		return kAXErrorIllegalArgument;
	return request(element, options & kAXCopyMultipleAttributeOptionStopOnError ? kAXOperationMultipleValuesStopOnError :
		kAXOperationMultipleValues, NULL, attributes, values);
}

AXError AXUIElementIsAttributeSettable(AXUIElementRef element, CFStringRef attribute, Boolean *settable)
{
	CFTypeRef boolean;
	if (element == NULL || attribute == NULL || settable == NULL)
		return kAXErrorIllegalArgument;
	const AXError error = request(element, kAXOperationIsSettable, attribute, NULL, &boolean);
	if (error == kAXErrorSuccess) {
		*settable = CFBooleanGetValue(boolean);
		CFRelease(boolean);
	}
	return error;
}

AXError AXUIElementSetAttributeValue(AXUIElementRef element, CFStringRef attribute, CFTypeRef value)
{
	if (element == NULL || attribute == NULL || value == NULL)
		return kAXErrorIllegalArgument;
	const AXError error = request(element, kAXOperationSetValue, attribute, value, NULL);
	// The application activates itself, but the window system can want the consent of the process that has the focus.
	if (error == kAXErrorSuccess && element->token == 0 && CFEqual(attribute, CFSTR("AXFrontmost")) &&
			CFEqual(value, kCFBooleanTrue))
		_CGSGiveFocusToProcess(element->pid);
	return error;
}

AXError AXUIElementCopyParameterizedAttributeNames(AXUIElementRef element, CFArrayRef *names)
{
	if (element == NULL || names == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationParameterizedNames, NULL, NULL, names);
}

AXError AXUIElementCopyParameterizedAttributeValue(AXUIElementRef element, CFStringRef parameterizedAttribute,
	CFTypeRef parameter, CFTypeRef *result)
{
	if (element == NULL || parameterizedAttribute == NULL || parameter == NULL || result == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationParameterizedValue, parameterizedAttribute, parameter, result);
}

AXError AXUIElementCopyActionNames(AXUIElementRef element, CFArrayRef *names)
{
	if (element == NULL || names == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationActionNames, NULL, NULL, names);
}

AXError AXUIElementCopyActionDescription(AXUIElementRef element, CFStringRef action, CFStringRef *description)
{
	if (element == NULL || action == NULL || description == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationActionDescription, action, NULL, description);
}

AXError AXUIElementPerformAction(AXUIElementRef element, CFStringRef action)
{
	if (element == NULL || action == NULL)
		return kAXErrorIllegalArgument;
	return request(element, kAXOperationPerformAction, action, NULL, NULL);
}

// The process that has the frontmost window at a point, or 0
static pid_t processAtPosition(CGPoint point)
{
	CFArrayRef windows = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	pid_t pid = 0;

	for (CFIndex i = 0; windows != NULL && pid == 0 && i < CFArrayGetCount(windows); i++) {
		CFDictionaryRef window = CFArrayGetValueAtIndex(windows, i), bounds = CFDictionaryGetValue(window, kCGWindowBounds);
		CFNumberRef owner = CFDictionaryGetValue(window, kCGWindowOwnerPID);
		CGRect frame;
		if (bounds != NULL && owner != NULL && CGRectMakeWithDictionaryRepresentation(bounds, &frame) &&
				CGRectContainsPoint(frame, point))
			CFNumberGetValue(owner, kCFNumberIntType, &pid);
	}
	if (windows != NULL)
		CFRelease(windows);
	return pid;
}

AXError AXUIElementCopyElementAtPosition(AXUIElementRef application, float x, float y, AXUIElementRef *element)
{
	if (application == NULL || element == NULL)
		return kAXErrorIllegalArgument;
	const CGPoint point = { x, y };
	AXUIElementRef owner = NULL;
	if (CFGetTypeID(application) == AXUIElementGetTypeID() && application->systemWide) {
		const pid_t pid = processAtPosition(point);
		if (pid == 0)
			return kAXErrorNoValue;
		application = owner = AXUIElementCreateApplication(pid);
	}
	AXValueRef argument = AXValueCreate(kAXValueTypeCGPoint, &point);
	const AXError error = request(application, kAXOperationElementAtPosition, NULL, argument, element);
	CFRelease(argument);
	if (owner != NULL)
		CFRelease(owner);
	return error;
}
