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
#include "AXUIElementInternal.h"
#include <pthread.h>
#include <unistd.h>

// 0 for the default
static float globalTimeout;

static Boolean elementEqual(CFTypeRef a, CFTypeRef b)
{
	const struct __AXUIElement *x = a, *y = b;
	return x->systemWide == y->systemWide && x->pid == y->pid && x->token == y->token && x->pidVersion == y->pidVersion;
}

static CFHashCode elementHash(CFTypeRef cf)
{
	const struct __AXUIElement *element = cf;
	return element->pid + (CFHashCode) element->token * 31;
}

static CFStringRef elementCopyDescription(CFTypeRef cf)
{
	const struct __AXUIElement *element = cf;
	if (element->systemWide)
		return CFStringCreateWithFormat(NULL, NULL, CFSTR("<AXUIElement System Wide %p>"), cf);
	if (element->token == 0)
		return CFStringCreateWithFormat(NULL, NULL, CFSTR("<AXUIElement Application %p> {pid=%d}"), cf, element->pid);
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("<AXUIElement %p> {pid=%d}"), cf, element->pid);
}

static const CFRuntimeClass elementClass = {
	0, "AXUIElement", NULL, NULL, NULL, elementEqual, elementHash, NULL, elementCopyDescription,
};

static CFTypeID elementTypeID;
static pthread_once_t registerOnce = PTHREAD_ONCE_INIT;

static void registerClass(void)
{
	elementTypeID = _CFRuntimeRegisterClass(&elementClass);
}

CFTypeID AXUIElementGetTypeID(void)
{
	pthread_once(&registerOnce, registerClass);
	return elementTypeID;
}

static AXUIElementRef createElement(Boolean systemWide, pid_t pid, UInt32 pidVersion, uint64_t token)
{
	struct __AXUIElement *element = (struct __AXUIElement *) _CFRuntimeCreateInstance(NULL,
		AXUIElementGetTypeID(), sizeof(struct __AXUIElement) - sizeof(CFRuntimeBase), NULL);
	if (element == NULL)
		return NULL;
	element->systemWide = systemWide;
	element->pid = pid;
	element->token = token;
	element->pidVersion = pidVersion;
	element->timeout = 0;
	return element;
}

// The process does not have to exist: requests to the element fail then
AXUIElementRef AXUIElementCreateApplication(pid_t pid)
{
	return createElement(false, pid, 0, 0);
}

AXUIElementRef axElementCreate(pid_t pid, UInt32 pidVersion, uint64_t token)
{
	return createElement(false, pid, token != 0 ? pidVersion : 0, token);
}

AXUIElementRef AXUIElementCreateSystemWide(void)
{
	return createElement(true, 0, 0, 0);
}

static Boolean isElement(AXUIElementRef element)
{
	return CFGetTypeID(element) == AXUIElementGetTypeID();
}

AXError AXUIElementGetPid(AXUIElementRef element, pid_t *pid)
{
	if (element == NULL || pid == NULL)
		return kAXErrorIllegalArgument;
	if (!isElement(element) || element->systemWide || element->pid <= 0)
		return kAXErrorInvalidUIElement;
	*pid = element->pid;
	return kAXErrorSuccess;
}

// The timeouts are only kept so far: no request is sent, so nothing waits for an answer.
AXError AXUIElementSetMessagingTimeout(AXUIElementRef element, float timeoutInSeconds)
{
	if (element == NULL || timeoutInSeconds < 0)
		return kAXErrorIllegalArgument;
	if (!isElement(element))
		return kAXErrorInvalidUIElement;
	if (element->systemWide)
		globalTimeout = timeoutInSeconds;
	else
		((struct __AXUIElement *) element)->timeout = timeoutInSeconds;
	return kAXErrorSuccess;
}

// Requests are stubs that always fail: Darling has no accessibility server yet, so this process does
// not support the accessibility API and no other one can be reached.
static AXError sendRequest(AXUIElementRef element)
{
	if (!isElement(element) || (!element->systemWide && element->pid <= 0))
		return kAXErrorInvalidUIElement;
	if (!element->systemWide && element->pid == getpid())
		return kAXErrorNotImplemented;
	return kAXErrorCannotComplete;
}

AXError AXUIElementCopyAttributeNames(AXUIElementRef element, CFArrayRef *names)
{
	if (element == NULL || names == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyAttributeValue(AXUIElementRef element, CFStringRef attribute, CFTypeRef *value)
{
	if (element == NULL || attribute == NULL || value == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementGetAttributeValueCount(AXUIElementRef element, CFStringRef attribute, CFIndex *count)
{
	if (element == NULL || attribute == NULL || count == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyAttributeValues(AXUIElementRef element, CFStringRef attribute, CFIndex index,
	CFIndex maxValues, CFArrayRef *values)
{
	if (element == NULL || attribute == NULL || index < 0 || maxValues < 0 || values == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyMultipleAttributeValues(AXUIElementRef element, CFArrayRef attributes,
	AXCopyMultipleAttributeOptions options, CFArrayRef *values)
{
	if (element == NULL || attributes == NULL || CFArrayGetCount(attributes) == 0 || values == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementIsAttributeSettable(AXUIElementRef element, CFStringRef attribute, Boolean *settable)
{
	if (element == NULL || attribute == NULL || settable == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementSetAttributeValue(AXUIElementRef element, CFStringRef attribute, CFTypeRef value)
{
	if (element == NULL || attribute == NULL || value == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyParameterizedAttributeNames(AXUIElementRef element, CFArrayRef *names)
{
	if (element == NULL || names == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyParameterizedAttributeValue(AXUIElementRef element, CFStringRef parameterizedAttribute,
	CFTypeRef parameter, CFTypeRef *result)
{
	if (element == NULL || parameterizedAttribute == NULL || parameter == NULL || result == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyActionNames(AXUIElementRef element, CFArrayRef *names)
{
	if (element == NULL || names == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyActionDescription(AXUIElementRef element, CFStringRef action, CFStringRef *description)
{
	if (element == NULL || action == NULL || description == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementPerformAction(AXUIElementRef element, CFStringRef action)
{
	if (element == NULL || action == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(element);
}

AXError AXUIElementCopyElementAtPosition(AXUIElementRef application, float x, float y, AXUIElementRef *element)
{
	if (application == NULL || element == NULL)
		return kAXErrorIllegalArgument;
	return sendRequest(application);
}
