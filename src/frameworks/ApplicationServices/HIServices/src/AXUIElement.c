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
#include <HIServices/AXServer.h>
#include <pthread.h>

float axGlobalTimeout;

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

static void elementFinalize(CFTypeRef cf)
{
	const struct __AXUIElement *element = cf;
	if (element->owner)
		CFRelease(element->owner);
}

static const CFRuntimeClass elementClass = {
	0, "AXUIElement", NULL, NULL, elementFinalize, elementEqual, elementHash, NULL, elementCopyDescription,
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
	element->owner = NULL;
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

AXUIElementRef AXServerCreateElementWithOwner(AXServerToken token, CFTypeRef owner)
{
	struct __AXUIElement *element = (struct __AXUIElement *) AXServerCreateElement(token);
	if (element && owner)
		element->owner = CFRetain(owner);
	return element;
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

AXError AXUIElementSetMessagingTimeout(AXUIElementRef element, float timeoutInSeconds)
{
	if (element == NULL || timeoutInSeconds < 0)
		return kAXErrorIllegalArgument;
	if (!isElement(element))
		return kAXErrorInvalidUIElement;
	if (element->systemWide)
		axGlobalTimeout = timeoutInSeconds;
	else
		((struct __AXUIElement *) element)->timeout = timeoutInSeconds;
	return kAXErrorSuccess;
}
