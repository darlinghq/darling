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
#include <HIServices/AXValue.h>
#include <HIServices/AXError.h>
#include <CoreFoundation/CFRuntime.h>
#include <CoreGraphics/CoreGraphics.h>
#include <pthread.h>
#include <string.h>

struct __AXValue {
	CFRuntimeBase base;
	AXValueType type;
	union {
		CGPoint point;
		CGSize size;
		CGRect rect;
		CFRange range;
		AXError error;
	} data;
};

// 0 for a type that is not one of the five
static size_t dataSize(AXValueType type)
{
	switch (type) {
		case kAXValueTypeCGPoint: return sizeof(CGPoint);
		case kAXValueTypeCGSize: return sizeof(CGSize);
		case kAXValueTypeCGRect: return sizeof(CGRect);
		case kAXValueTypeCFRange: return sizeof(CFRange);
		case kAXValueTypeAXError: return sizeof(AXError);
		default: return 0;
	}
}

static Boolean valueEqual(CFTypeRef a, CFTypeRef b)
{
	const struct __AXValue *x = a, *y = b;
	return x->type == y->type && memcmp(&x->data, &y->data, dataSize(x->type)) == 0;
}

static CFHashCode valueHash(CFTypeRef cf)
{
	const struct __AXValue *value = cf;
	const UInt8 *bytes = (const UInt8 *) &value->data;
	size_t size = dataSize(value->type);
	CFHashCode hash = value->type;
	for (size_t i = 0; i < size; i++)
		hash = hash * 33 + bytes[i];
	return hash;
}

static CFStringRef valueCopyDescription(CFTypeRef cf)
{
	const struct __AXValue *value = cf;
	switch (value->type) {
		case kAXValueTypeCGPoint:
			return CFStringCreateWithFormat(NULL, NULL,
				CFSTR("<AXValue %p> {value = x:%f y:%f type = kAXValueCGPointType}"), cf,
				value->data.point.x, value->data.point.y);
		case kAXValueTypeCGSize:
			return CFStringCreateWithFormat(NULL, NULL,
				CFSTR("<AXValue %p> {value = w:%f h:%f type = kAXValueCGSizeType}"), cf,
				value->data.size.width, value->data.size.height);
		case kAXValueTypeCGRect:
			return CFStringCreateWithFormat(NULL, NULL,
				CFSTR("<AXValue %p> {value = x:%f y:%f w:%f h:%f type = kAXValueCGRectType}"), cf,
				value->data.rect.origin.x, value->data.rect.origin.y,
				value->data.rect.size.width, value->data.rect.size.height);
		case kAXValueTypeCFRange:
			return CFStringCreateWithFormat(NULL, NULL,
				CFSTR("<AXValue %p> {value = location:%ld length:%ld type = kAXValueCFRangeType}"), cf,
				(long) value->data.range.location, (long) value->data.range.length);
		default:
			return CFStringCreateWithFormat(NULL, NULL,
				CFSTR("<AXValue %p> {value = error:%d type = kAXValueAXErrorType}"), cf, (int) value->data.error);
	}
}

static const CFRuntimeClass valueClass = {
	0, "AXValue", NULL, NULL, NULL, valueEqual, valueHash, NULL, valueCopyDescription,
};

static CFTypeID valueTypeID;
static pthread_once_t registerOnce = PTHREAD_ONCE_INIT;

static void registerClass(void)
{
	valueTypeID = _CFRuntimeRegisterClass(&valueClass);
}

CFTypeID AXValueGetTypeID(void)
{
	pthread_once(&registerOnce, registerClass);
	return valueTypeID;
}

AXValueRef AXValueCreate(AXValueType theType, const void *valuePtr)
{
	size_t size = dataSize(theType);
	if (size == 0 || valuePtr == NULL)
		return NULL;
	struct __AXValue *value = (struct __AXValue *) _CFRuntimeCreateInstance(NULL, AXValueGetTypeID(),
		sizeof(struct __AXValue) - sizeof(CFRuntimeBase), NULL);
	if (value == NULL)
		return NULL;
	value->type = theType;
	memcpy(&value->data, valuePtr, size);
	return value;
}

AXValueType AXValueGetType(AXValueRef value)
{
	if (value == NULL || CFGetTypeID(value) != AXValueGetTypeID())
		return kAXValueTypeIllegal;
	return value->type;
}

Boolean AXValueGetValue(AXValueRef value, AXValueType theType, void *valuePtr)
{
	if (theType == kAXValueTypeIllegal || AXValueGetType(value) != theType)
		return false;
	memcpy(valuePtr, &value->data, dataSize(theType));
	return true;
}
