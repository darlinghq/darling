/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/HIView.h>
#include <CarbonCore/MacErrors.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include "ControlsInternal.h"

struct ImageView {
	HIViewRef view;
	CGImageRef image;
	float alpha;
	bool opaque, scaleToFit;
};

static OSStatus imageViewDraw(struct ImageView* state, EventRef event)
{
	if (!state->image)
		return noErr;
	CGContextRef context;
	OSStatus status = GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
		sizeof(context), NULL, &context);
	if (status != noErr)
		return status;

	HIRect bounds;
	HIViewGetBounds(state->view, &bounds);
	CGRect destination = bounds;
	if (!state->scaleToFit)
	{
		CGFloat width = CGImageGetWidth(state->image), height = CGImageGetHeight(state->image);
		// GUESS: center the natural-size image within the view.
		destination = CGRectMake(CGRectGetMidX(bounds) - width / 2, CGRectGetMidY(bounds) - height / 2, width, height);
	}

	CGContextSaveGState(context);
	CGContextClipToRect(context, bounds);
	CGContextSetAlpha(context, state->alpha);
	status = HIViewDrawCGImage(context, &destination, state->image);
	CGContextRestoreGState(context);
	return status;
}

static OSStatus imageViewEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct ImageView* state = data;
	if (GetEventClass(event) == kEventClassHIObject)
	{
		if (GetEventKind(event) == kEventHIObjectConstruct)
		{
			HIObjectRef object;
			OSStatus status = GetEventParameter(event, kEventParamHIObjectInstance, typeHIObjectRef, NULL,
				sizeof(object), NULL, &object);
			if (status != noErr)
				return status;
			state = calloc(1, sizeof(*state));
			if (!state)
				return memFullErr;
			state->view = (HIViewRef) object;
			// GUESS: start at full alpha, with no opaque or scaling override.
			state->alpha = 1;
			status = SetEventParameter(event, kEventParamHIObjectInstance, typeVoidPtr, sizeof(state), &state);
			if (status != noErr)
				free(state);
			return status;
		}
		if (GetEventKind(event) == kEventHIObjectDestruct)
		{
			if (state->image)
				CGImageRelease(state->image);
			free(state);
			return noErr;
		}
	}
	else if (GetEventKind(event) == kEventControlDraw)
		return imageViewDraw(state, event);
	else if (GetEventKind(event) == kEventControlGetPartRegion)
	{
		HIViewPartCode part;
		OSStatus status = GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL,
			sizeof(part), NULL, &part);
		if (status != noErr || part != kHIViewOpaqueMetaPart || !state->opaque)
			return eventNotHandledErr;

		HIRect bounds;
		HIViewGetBounds(state->view, &bounds);
		HIShapeRef shape = HIShapeCreateWithRect(&bounds);
		if (!shape)
			return memFullErr;
		status = SetEventParameter(event, kEventParamShape, typeHIShapeRef, sizeof(shape), &shape);
		if (status != noErr)
			CFRelease(shape);
		return status;
	}
	return eventNotHandledErr;
}

static pthread_once_t imageViewOnce = PTHREAD_ONCE_INIT;
static OSStatus imageViewRegistration;

static void registerImageView(void)
{
	const EventTypeSpec events[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct },
		{ kEventClassControl, kEventControlDraw },
		{ kEventClassControl, kEventControlGetPartRegion },
	};
	imageViewRegistration = HIObjectRegisterSubclass(kHIImageViewClassID, kHIViewClassID, 0,
		imageViewEvent, GetEventTypeCount(events), events, NULL, NULL);
}

static struct ImageView* imageViewOf(HIViewRef view)
{
	return HIObjectDynamicCast((HIObjectRef) view, kHIImageViewClassID);
}

OSStatus HIImageViewCreate(CGImageRef inImage, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	*outControl = NULL;
	if (inImage && CFGetTypeID(inImage) != CGImageGetTypeID())
		return paramErr;
	pthread_once(&imageViewOnce, registerImageView);
	if (imageViewRegistration != noErr)
		return imageViewRegistration;

	HIObjectRef object;
	OSStatus status = HIObjectCreate(kHIImageViewClassID, NULL, &object);
	if (status != noErr)
		return status;

	HIViewRef view = (HIViewRef) object;
	_HIControlSetKind(view, kControlKindHIImageView);
	HIImageViewSetImage(view, inImage);
	if (inImage)
	{
		HIRect frame = CGRectMake(0, 0, CGImageGetWidth(inImage), CGImageGetHeight(inImage));
		HIViewSetFrame(view, &frame);
	}
	*outControl = view;
	return noErr;
}

OSStatus HIImageViewSetOpaque(HIViewRef inView, Boolean inOpaque)
{
	struct ImageView* state = imageViewOf(inView);
	if (!state)
		return paramErr;
	state->opaque = inOpaque != 0;
	return HIViewSetNeedsDisplay(inView, true);
}

Boolean HIImageViewIsOpaque(HIViewRef inView)
{
	struct ImageView* state = imageViewOf(inView);
	return state && state->opaque;
}

OSStatus HIImageViewSetAlpha(HIViewRef inView, float inAlpha)
{
	struct ImageView* state = imageViewOf(inView);
	if (!state || !isfinite(inAlpha) || inAlpha < 0 || inAlpha > 1)
		return paramErr;
	state->alpha = inAlpha;
	return HIViewSetNeedsDisplay(inView, true);
}

float HIImageViewGetAlpha(HIViewRef inView)
{
	struct ImageView* state = imageViewOf(inView);
	return state ? state->alpha : 0;
}

OSStatus HIImageViewSetScaleToFit(HIViewRef inView, Boolean inScaleToFit)
{
	struct ImageView* state = imageViewOf(inView);
	if (!state)
		return paramErr;
	state->scaleToFit = inScaleToFit != 0;
	return HIViewSetNeedsDisplay(inView, true);
}

Boolean HIImageViewGetScaleToFit(HIViewRef inView)
{
	struct ImageView* state = imageViewOf(inView);
	return state && state->scaleToFit;
}

OSStatus HIImageViewSetImage(HIViewRef inView, CGImageRef inImage)
{
	struct ImageView* state = imageViewOf(inView);
	if (!state || (inImage && CFGetTypeID(inImage) != CGImageGetTypeID()))
		return paramErr;
	CGImageRef oldImage = state->image;
	state->image = inImage ? CGImageRetain(inImage) : NULL;
	if (oldImage)
		CGImageRelease(oldImage);
	return HIViewSetNeedsDisplay(inView, true);
}

CGImageRef HIImageViewCopyImage(HIViewRef inView)
{
	struct ImageView* state = imageViewOf(inView);
	return state && state->image ? CGImageRetain(state->image) : NULL;
}
#endif
