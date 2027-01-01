/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/HIGeometry.h>
#include <HIToolbox/HIView.h>
#include <HIToolbox/MacWindows.h>
#include <CarbonCore/MacErrors.h>

float HIGetScaleFactor(void)
{
	// GUESS: derive the global scale from the main display.
	CGDirectDisplayID display = CGMainDisplayID();
	CGRect bounds = CGDisplayBounds(display);
	size_t pixels = CGDisplayPixelsWide(display);

	return bounds.size.width > 0 && pixels ? pixels / bounds.size.width : 1;
}

// Express a coordinate space as a translation and scale from 72 dpi global space.
static bool coordinateSpace(HICoordinateSpace space, void* object, HIPoint* origin, CGFloat* scale)
{
	*origin = CGPointZero;
	*scale = 1;
	switch (space)
	{
		case kHICoordSpace72DPIGlobal:
			return true;
		case kHICoordSpaceScreenPixel:
			*scale = HIGetScaleFactor();
			return true;
		case kHICoordSpaceView:
			if (!object || HIViewConvertPoint(origin, object, NULL) != noErr)
				return false;
			object = HIViewGetWindow(object);
			if (!object)
				return false;
			// A view's origin was converted to the window's space.
			/* fall through */
		case kHICoordSpaceWindow:
		{
			Rect rect;
			if (GetWindowBounds(object, kWindowStructureRgn, &rect) != noErr)
				return false;
			origin->x += rect.left;
			origin->y += rect.top;
			return true;
		}
		default:
			return false;
	}
}

void HIPointConvert(HIPoint* ioPoint, HICoordinateSpace inSourceSpace, void* inSourceObject,
	HICoordinateSpace inDestinationSpace, void* inDestinationObject)
{
	HIPoint source, destination;
	CGFloat from, to;

	if (!ioPoint || !coordinateSpace(inSourceSpace, inSourceObject, &source, &from) ||
		!coordinateSpace(inDestinationSpace, inDestinationObject, &destination, &to))
		return;

	ioPoint->x = (ioPoint->x / from + source.x - destination.x) * to;
	ioPoint->y = (ioPoint->y / from + source.y - destination.y) * to;
}

void HISizeConvert(HISize* ioSize, HICoordinateSpace inSourceSpace, void* inSourceObject,
	HICoordinateSpace inDestinationSpace, void* inDestinationObject)
{
	HIPoint origin;
	CGFloat from, to;

	if (!ioSize || !coordinateSpace(inSourceSpace, inSourceObject, &origin, &from) ||
		!coordinateSpace(inDestinationSpace, inDestinationObject, &origin, &to))
		return;

	ioSize->width *= to / from;
	ioSize->height *= to / from;
}

void HIRectConvert(HIRect* ioRect, HICoordinateSpace inSourceSpace, void* inSourceObject,
	HICoordinateSpace inDestinationSpace, void* inDestinationObject)
{
	if (!ioRect)
		return;
	HIPointConvert(&ioRect->origin, inSourceSpace, inSourceObject, inDestinationSpace, inDestinationObject);
	HISizeConvert(&ioRect->size, inSourceSpace, inSourceObject, inDestinationSpace, inDestinationObject);
}
#endif
