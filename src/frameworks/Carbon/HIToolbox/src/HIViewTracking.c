/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include "HIViewPrivate.h"

struct OpaqueHIViewTrackingAreaRef {
	HIViewTrackingAreaRef next;
	HIViewRef view;
	HIShapeRef shape;
	HIViewTrackingAreaID id;
	bool inside;
	unsigned holds;
};

static HIViewTrackingAreaRef areas;

static bool isArea(HIViewTrackingAreaRef area)
{
	for (HIViewTrackingAreaRef item = areas; item; item = item->next)
	{
		if (item == area)
			return true;
	}
	return false;
}

static void releaseArea(HIViewTrackingAreaRef area)
{
	if (--area->holds == 0)
	{
		if (area->shape)
			CFRelease(area->shape);
		free(area);
	}
}

OSStatus HIViewNewTrackingArea(HIViewRef view, HIShapeRef shape, HIViewTrackingAreaID id, HIViewTrackingAreaRef* result)
{
	if (!result)
		return paramErr;
	*result = NULL;
	if (!HIViewIsValid(view) || (shape && CFGetTypeID(shape) != HIShapeGetTypeID()))
		return paramErr;
	HIViewTrackingAreaRef area = calloc(1, sizeof(*area));
	if (!area)
		return memFullErr;
	area->shape = shape ? HIShapeCreateCopy(shape) : NULL;
	if (shape && !area->shape)
	{
		free(area);
		return memFullErr;
	}
	area->view = view;
	area->id = id;
	area->holds = 1;
	area->next = areas;
	areas = area;
	*result = area;
	return noErr;
}

OSStatus HIViewChangeTrackingArea(HIViewTrackingAreaRef area, HIShapeRef shape)
{
	if (!isArea(area) || (shape && CFGetTypeID(shape) != HIShapeGetTypeID()))
		return paramErr;
	HIShapeRef copy = shape ? HIShapeCreateCopy(shape) : NULL;
	if (shape && !copy)
		return memFullErr;
	if (area->shape)
		CFRelease(area->shape);
	area->shape = copy;
	return noErr;
}

OSStatus HIViewGetTrackingAreaID(HIViewTrackingAreaRef area, HIViewTrackingAreaID* id)
{
	if (!isArea(area) || !id)
		return paramErr;
	*id = area->id;
	return noErr;
}

static void unlinkArea(HIViewTrackingAreaRef* link)
{
	HIViewTrackingAreaRef area = *link;
	*link = area->next;
	area->view = NULL;
	releaseArea(area);
}

OSStatus HIViewDisposeTrackingArea(HIViewTrackingAreaRef area)
{
	for (HIViewTrackingAreaRef* link = &areas; *link; link = &(*link)->next)
	{
		if (*link == area)
		{
			unlinkArea(link);
			return noErr;
		}
	}
	return paramErr;
}

void _HIForgetViewTrackingAreas(HIViewRef view)
{
	HIViewTrackingAreaRef* link = &areas;
	while (*link)
	{
		if ((*link)->view == view)
			unlinkArea(link);
		else
			link = &(*link)->next;
	}
}

static bool areaContains(HIViewTrackingAreaRef area, WindowRef window, HIPoint global)
{
	HIViewRef view = area->view;
	if (!window || HIViewGetWindow(view) != window || !HIViewIsVisible(view))
		return false;
	HIPoint local = global;
	HIPointConvert(&local, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceView, view);
	if (area->shape && !HIShapeContainsPoint(area->shape, &local))
		return false;
	for (HIViewRef ancestor = view; ancestor; ancestor = HIViewGetSuperview(ancestor))
	{
		HIRect bounds;
		HIViewGetBounds(ancestor, &bounds);
		if (!CGRectContainsPoint(bounds, local) || !HIViewIsLatentlyVisible(ancestor))
			return false;
		HIViewRef parent = HIViewGetSuperview(ancestor);
		if (parent && HIViewConvertPoint(&local, ancestor, parent) != noErr)
			return false;
	}
	return true;
}

void _HIUpdateViewTrackingAreas(WindowRef window, HIPoint global, EventTime time)
{
	if (!areas)
		return;
	CFMutableArrayRef changed = CFArrayCreateMutable(NULL, 0, NULL);
	if (!changed)
		return;
	for (HIViewTrackingAreaRef area = areas; area; area = area->next)
	{
		bool inside = areaContains(area, window, global);
		if (inside != area->inside)
		{
			area->inside = inside;
			area->holds++;
			CFArrayAppendValue(changed, area);
		}
	}
	for (CFIndex i = 0; i < CFArrayGetCount(changed); i++)
	{
		HIViewTrackingAreaRef area = (HIViewTrackingAreaRef) CFArrayGetValueAtIndex(changed, i);
		HIViewRef view = area->view;
		EventRef event;
		if (view && CreateEvent(NULL, kEventClassControl, area->inside ? kEventControlTrackingAreaEntered :
			kEventControlTrackingAreaExited, time, 0, &event) == noErr)
		{
			SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(view), &view);
			SetEventParameter(event, kEventParamHIViewTrackingArea, typeHIViewTrackingAreaRef, sizeof(area), &area);
			SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(global), &global);
			SendEventToEventTarget(event, HIViewGetEventTarget(view));
			ReleaseEvent(event);
		}
		releaseArea(area);
	}
	CFRelease(changed);
}

OSStatus HICreateTransformedCGImage(CGImageRef image, OptionBits transform, CGImageRef* result)
{
	if (!result)
		return paramErr;
	*result = NULL;
	if (!image || CFGetTypeID(image) != CGImageGetTypeID() ||
		(transform & ~(kHITransformDisabled | kHITransformSelected)))
		return paramErr;
	if (transform == kHITransformNone)
	{
		*result = CGImageRetain(image);
		return noErr;
	}

	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	if (!width || !height || width > SIZE_MAX / 4 / height)
		return paramErr;
	CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
	if (!colors)
		return memFullErr;
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, colors,
		(CGBitmapInfo) (kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast));
	CGColorSpaceRelease(colors);
	if (!context)
		return memFullErr;
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	UInt8* pixel = CGBitmapContextGetData(context);
	// GUESS: dim disabled images, and shade selected images, while preserving premultiplication.
	for (size_t i = 0; i < width * height; i++, pixel += 4)
	{
		if (transform & kHITransformSelected)
		{
			for (unsigned j = 0; j < 3; j++)
				pixel[j] = pixel[j] * 3 / 4;
		}
		if (transform & kHITransformDisabled)
		{
			unsigned gray = (pixel[0] * 77 + pixel[1] * 150 + pixel[2] * 29) / 256;
			pixel[0] = pixel[1] = pixel[2] = gray / 2;
			pixel[3] /= 2;
		}
	}
	*result = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	return *result ? noErr : memFullErr;
}
#endif
