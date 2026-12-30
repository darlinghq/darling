/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <CarbonCore/MacErrors.h>
#include <limits.h>
#include <math.h>
#include "ControlsInternal.h"

OSStatus HIViewGetLayoutInfo(HIViewRef inView, HILayoutInfo* outLayoutInfo)
{
	if (!HIViewIsValid(inView) || !outLayoutInfo)
		return paramErr;
	HILayoutInfo* info = _HIViewLayoutInfo(inView, false);
	// GUESS: a view without layout information starts with no constraints.
	*outLayoutInfo = info ? *info : (HILayoutInfo) { .version = kHILayoutInfoVersionZero };
	return noErr;
}

static bool validBinding(HISideBinding binding)
{
	return binding.kind <= kHILayoutBindMax && isfinite(binding.offset) &&
		(!binding.toView || HIViewIsValid(binding.toView));
}

static bool validScale(HIAxisScale scale)
{
	return scale.kind == kHILayoutScaleAbsolute && isfinite(scale.ratio) && scale.ratio >= 0 &&
		(!scale.toView || HIViewIsValid(scale.toView));
}

static bool validPosition(HIAxisPosition position)
{
	return position.kind <= kHILayoutPositionMax && isfinite(position.offset) &&
		(!position.toView || HIViewIsValid(position.toView));
}

OSStatus HIViewSetLayoutInfo(HIViewRef inView, const HILayoutInfo* inLayoutInfo)
{
	if (!HIViewIsValid(inView) || !inLayoutInfo || inLayoutInfo->version != kHILayoutInfoVersionZero ||
		!validBinding(inLayoutInfo->binding.top) || !validBinding(inLayoutInfo->binding.left) ||
		!validBinding(inLayoutInfo->binding.bottom) || !validBinding(inLayoutInfo->binding.right) ||
		!validScale(inLayoutInfo->scale.x) || !validScale(inLayoutInfo->scale.y) ||
		!validPosition(inLayoutInfo->position.x) || !validPosition(inLayoutInfo->position.y))
		return paramErr;
	HILayoutInfo* info = _HIViewLayoutInfo(inView, true);
	if (!info)
		return memFullErr;

	*info = *inLayoutInfo;
	return noErr;
}

Boolean HIViewIsLayoutLatentlyActive(HIViewRef inView)
{
	unsigned* count = _HIViewLayoutSuspension(inView);
	return count && *count == 0;
}

Boolean HIViewIsLayoutActive(HIViewRef inView)
{
	if (!HIViewIsValid(inView))
		return false;
	for (HIViewRef view = inView; view; view = HIViewGetSuperview(view))
	{
		if (!HIViewIsLayoutLatentlyActive(view))
			return false;
	}
	return true;
}

OSStatus HIViewSuspendLayout(HIViewRef inView)
{
	unsigned* count = _HIViewLayoutSuspension(inView);
	if (!count || *count == UINT_MAX)
		return paramErr;
	++*count;
	return noErr;
}

OSStatus HIViewResumeLayout(HIViewRef inView)
{
	unsigned* count = _HIViewLayoutSuspension(inView);
	if (!count || *count == 0)
		return paramErr;
	--*count;
	return *count == 0 ? HIViewApplyLayout(inView) : noErr;
}

static bool referenceBounds(HIViewRef parent, HIViewRef reference, HIRect* bounds)
{
	if (!reference || reference == parent)
		return HIViewGetBounds(parent, bounds) == noErr;
	if (!HIViewIsValid(reference) || HIViewGetWindow(reference) != HIViewGetWindow(parent))
		return false;
	HIViewRef referenceRoot = reference, parentRoot = parent;
	while (HIViewGetSuperview(referenceRoot))
		referenceRoot = HIViewGetSuperview(referenceRoot);
	while (HIViewGetSuperview(parentRoot))
		parentRoot = HIViewGetSuperview(parentRoot);
	if (referenceRoot != parentRoot)
		return false;

	return HIViewGetBounds(reference, bounds) == noErr && HIViewConvertRect(bounds, reference, parent) == noErr;
}

static CGFloat referenceOrigin(HIRect bounds, bool horizontal)
{
	return horizontal ? bounds.origin.x : bounds.origin.y;
}

static CGFloat referenceSize(HIRect bounds, bool horizontal)
{
	return horizontal ? bounds.size.width : bounds.size.height;
}

static bool referenceEdge(HIViewRef parent, HISideBinding binding, bool horizontal, CGFloat* edge)
{
	HIRect bounds;
	if (!referenceBounds(parent, binding.toView, &bounds))
		return false;
	*edge = referenceOrigin(bounds, horizontal) + binding.offset;
	if (binding.kind == kHILayoutBindMax)
		*edge += referenceSize(bounds, horizontal);
	return true;
}

static OSStatus layoutAxis(HIViewRef parent, HISideBinding lead, HISideBinding trail, HIAxisScale scale,
	HIAxisPosition position, bool horizontal, CGFloat* origin, CGFloat* size)
{
	HIRect bounds;
	CGFloat start = 0, end = 0;
	if (scale.ratio != 0)
	{
		if (!referenceBounds(parent, scale.toView, &bounds))
			return paramErr;
		*size = referenceSize(bounds, horizontal) * scale.ratio;
	}
	if (lead.kind && !referenceEdge(parent, lead, horizontal, &start))
		return paramErr;
	if (trail.kind && !referenceEdge(parent, trail, horizontal, &end))
		return paramErr;

	// GUESS: two bindings determine the extent, then a single binding takes precedence over positioning.
	if (lead.kind && trail.kind)
		*size = fmax(0, end - start);
	if (lead.kind)
		*origin = start;
	else if (trail.kind)
		*origin = end - *size;
	else if (position.kind)
	{
		if (!referenceBounds(parent, position.toView, &bounds))
			return paramErr;
		*origin = referenceOrigin(bounds, horizontal) + position.offset;
		CGFloat extra = referenceSize(bounds, horizontal) - *size;
		if (position.kind == kHILayoutPositionMax)
			*origin += extra;
		else if (position.kind == kHILayoutPositionCenter)
			*origin += extra / 2;
	}
	return isfinite(*origin) && isfinite(*size) ? noErr : paramErr;
}

static OSStatus applyViewLayout(HIViewRef view, const HILayoutInfo* info)
{
	HIRect frame;
	HIViewRef parent = HIViewGetSuperview(view);
	if (!parent || !info)
		return noErr;

	OSStatus status = HIViewGetFrame(view, &frame);
	if (status == noErr)
		status = layoutAxis(parent, info->binding.left, info->binding.right, info->scale.x, info->position.x,
			true, &frame.origin.x, &frame.size.width);
	if (status == noErr)
		status = layoutAxis(parent, info->binding.top, info->binding.bottom, info->scale.y, info->position.y,
			false, &frame.origin.y, &frame.size.height);
	return status == noErr ? HIViewSetFrame(view, &frame) : status;
}

OSStatus _HIViewLayoutSubviews(HIViewRef view)
{
	if (!HIViewIsLayoutActive(view))
		return noErr;
	OSStatus result = noErr;

	for (HIViewRef child = HIViewGetFirstSubview(view); child && HIViewIsValid(view);)
	{
		HIViewRef next = HIViewGetNextView(child);
		if (HIViewIsLayoutLatentlyActive(child))
		{
			OSStatus status = applyViewLayout(child, _HIViewLayoutInfo(child, false));
			if (result == noErr)
				result = status;
		}
		child = HIViewIsValid(next) ? next : NULL;
	}
	return result;
}

OSStatus HIViewApplyLayout(HIViewRef inView)
{
	if (!HIViewIsValid(inView))
		return paramErr;
	if (!HIViewIsLayoutActive(inView))
		return noErr;
	OSStatus status = applyViewLayout(inView, _HIViewLayoutInfo(inView, false));
	return status == noErr ? _HIViewLayoutSubviews(inView) : status;
}
#endif
