/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include "HIViewPrivate.h"
#include <pthread.h>

struct ScrollInfo {
	HISize image, visible, line;
	HIPoint origin;
};

struct ScrollView {
	HIViewRef view, child, vertical, horizontal, grow;
	EventHandlerRef childHandler;
	OptionBits options;
	bool autoHide, arranging;
};

struct GrowBox { HIViewRef view; bool transparent; };

static struct ScrollView* scrollOf(HIViewRef view)
{
	return HIObjectDynamicCast((HIObjectRef) view, kHIScrollViewClassID);
}

static struct GrowBox* growOf(HIViewRef view)
{
	return HIObjectDynamicCast((HIObjectRef) view, kHIGrowBoxViewClassID);
}

static OSStatus getInfo(struct ScrollView* view, struct ScrollInfo* info)
{
	if (!view->child)
		return eventNotHandledErr;
	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassScrollable, kEventScrollableGetInfo, GetCurrentEventTime(), 0, &event);
	if (status != noErr)
		return status;
	status = SendEventToEventTargetWithOptions(event, HIViewGetEventTarget(view->child), kEventTargetDontPropagate);
	if (!status)
		status = GetEventParameter(event, kEventParamImageSize, typeHISize, NULL, sizeof(info->image), NULL, &info->image);
	if (!status)
		status = GetEventParameter(event, kEventParamViewSize, typeHISize, NULL, sizeof(info->visible), NULL, &info->visible);
	if (!status)
		status = GetEventParameter(event, kEventParamLineSize, typeHISize, NULL, sizeof(info->line), NULL, &info->line);
	if (!status)
		status = GetEventParameter(event, kEventParamOrigin, typeHIPoint, NULL, sizeof(info->origin), NULL, &info->origin);
	ReleaseEvent(event);
	if (!status && (!isfinite(info->image.width) || !isfinite(info->image.height) ||
		!isfinite(info->visible.width) || !isfinite(info->visible.height) ||
		!isfinite(info->line.width) || !isfinite(info->line.height) ||
		!isfinite(info->origin.x) || !isfinite(info->origin.y) ||
		info->image.width < 0 || info->image.height < 0 || info->visible.width < 0 ||
		info->visible.height < 0 || info->line.width < 0 || info->line.height < 0))
		return paramErr;
	return status;
}

static SInt32 scrollValue(CGFloat value)
{
	return fmax(0, fmin((double) INT32_MAX, value));
}

static void arrangeScrollView(struct ScrollView* view)
{
	if (view->arranging)
		return;
	view->arranging = true;
	HIRect bounds;
	HIViewGetBounds(view->view, &bounds);
	struct ScrollInfo info = { 0 };
	bool known = getInfo(view, &info) == noErr;
	bool vertical = view->vertical && (!view->autoHide || (known && info.image.height > bounds.size.height));
	bool horizontal = view->horizontal && (!view->autoHide || (known && info.image.width > bounds.size.width));
	if (known && view->autoHide)
	{
		vertical |= view->vertical && horizontal && info.image.height > fmax(0, bounds.size.height - 15);
		horizontal |= view->horizontal && vertical && info.image.width > fmax(0, bounds.size.width - 15);
	}
	HIRect content = bounds;
	if (vertical)
		content.size.width = fmax(0, content.size.width - 15);
	if (horizontal)
		content.size.height = fmax(0, content.size.height - 15);
	if (view->child)
		HIViewSetFrame(view->child, &content);
	known = getInfo(view, &info) == noErr;
	if (view->vertical)
	{
		HIRect frame = CGRectMake(CGRectGetMaxX(content), bounds.origin.y, 15, content.size.height);
		HIViewSetFrame(view->vertical, &frame);
		HIViewSetVisible(view->vertical, vertical);
		if (known)
		{
			SetControl32BitMaximum(view->vertical, scrollValue(info.image.height - info.visible.height));
			SetControl32BitValue(view->vertical, scrollValue(info.origin.y));
			SetControlViewSize(view->vertical, scrollValue(info.visible.height));
		}
	}
	if (view->horizontal)
	{
		HIRect frame = CGRectMake(bounds.origin.x, CGRectGetMaxY(content), content.size.width, 15);
		HIViewSetFrame(view->horizontal, &frame);
		HIViewSetVisible(view->horizontal, horizontal);
		if (known)
		{
			SetControl32BitMaximum(view->horizontal, scrollValue(info.image.width - info.visible.width));
			SetControl32BitValue(view->horizontal, scrollValue(info.origin.x));
			SetControlViewSize(view->horizontal, scrollValue(info.visible.width));
		}
	}
	if (view->grow)
	{
		HIRect frame = CGRectMake(CGRectGetMaxX(bounds) - 15, CGRectGetMaxY(bounds) - 15, 15, 15);
		HIViewSetFrame(view->grow, &frame);
		HIViewSetVisible(view->grow, vertical && horizontal);
	}
	view->arranging = false;
}

static OSStatus scrollTo(struct ScrollView* view, HIPoint point)
{
	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassScrollable, kEventScrollableScrollTo, GetCurrentEventTime(), 0, &event);
	if (status != noErr)
		return status;
	status = SetEventParameter(event, kEventParamOrigin, typeHIPoint, sizeof(point), &point);
	if (!status)
		status = SendEventToEventTargetWithOptions(event, HIViewGetEventTarget(view->child), kEventTargetDontPropagate);
	ReleaseEvent(event);
	if (!status)
		arrangeScrollView(view);
	return status;
}

static void scrollBarAction(ControlRef bar, ControlPartCode part)
{
	struct ScrollView* view = scrollOf(HIViewGetSuperview(bar));
	struct ScrollInfo info;
	if (!view || getInfo(view, &info) != noErr)
		return;
	bool vertical = bar == view->vertical;
	CGFloat* position = vertical ? &info.origin.y : &info.origin.x;
	CGFloat line = vertical ? info.line.height : info.line.width;
	CGFloat page = vertical ? info.visible.height : info.visible.width;
	CGFloat limit = vertical ? info.image.height - page : info.image.width - page;
	switch (part)
	{
		case kControlUpButtonPart: *position -= line; break;
		case kControlDownButtonPart: *position += line; break;
		case kControlPageUpPart: *position -= page; break;
		case kControlPageDownPart: *position += page; break;
		case kControlIndicatorPart: *position = GetControl32BitValue(bar); break;
		default: return;
	}
	*position = fmax(0, fmin(*position, limit));
	scrollTo(view, info.origin);
}

static OSStatus infoChanged(EventHandlerCallRef call, EventRef event, void* data)
{
	arrangeScrollView(data);
	return eventNotHandledErr;
}

static OSStatus scrollEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct ScrollView* view = data;
	UInt32 kind = GetEventKind(event);
	if (GetEventClass(event) == kEventClassHIObject)
	{
		if (kind == kEventHIObjectConstruct)
		{
			void* storage;
			HIViewRef control;
			OSStatus status = hiConstructStorage(event, sizeof(*view), &storage, &control);
			if (!status)
				((struct ScrollView*) storage)->view = control;
			return status;
		}
		if (kind == kEventHIObjectDestruct)
		{
			if (view->childHandler)
				RemoveEventHandler(view->childHandler);
			free(view);
			return noErr;
		}
	}
	if (kind == kEventControlBoundsChanged)
		arrangeScrollView(view);
	if (kind == kEventControlAddedSubControl || kind == kEventControlRemovingSubControl)
	{
		HIViewRef child;
		if (GetEventParameter(event, kEventParamControlSubControl, typeControlRef, NULL, sizeof(child), NULL, &child))
			return eventNotHandledErr;
		if (child == view->horizontal || child == view->vertical || child == view->grow)
			return eventNotHandledErr;
		if (kind == kEventControlRemovingSubControl && child != view->child)
			return eventNotHandledErr;
		if (view->childHandler)
		{
			RemoveEventHandler(view->childHandler);
			view->childHandler = NULL;
		}
		view->child = kind == kEventControlAddedSubControl ? child : NULL;
		if (view->child)
		{
			const EventTypeSpec changed = { kEventClassScrollable, kEventScrollableInfoChanged };
			InstallControlEventHandler(child, infoChanged, 1, &changed, view, &view->childHandler);
		}
		arrangeScrollView(view);
	}
	return eventNotHandledErr;
}

static OSStatus growEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct GrowBox* box = data;
	UInt32 kind = GetEventKind(event);
	if (GetEventClass(event) == kEventClassHIObject)
	{
		if (kind == kEventHIObjectConstruct)
		{
			void* storage;
			HIViewRef view;
			OSStatus status = hiConstructStorage(event, sizeof(*box), &storage, &view);
			if (!status)
				((struct GrowBox*) storage)->view = view;
			return status;
		}
		if (kind == kEventHIObjectDestruct)
		{
			free(box);
			return noErr;
		}
	}
	if (kind == kEventControlDraw && !box->transparent)
	{
		CGContextRef context;
		if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
			sizeof(context), NULL, &context) != noErr)
			return eventNotHandledErr;
		HIRect bounds;
		HIViewGetBounds(box->view, &bounds);
		CGContextSetGrayFillColor(context, 0.9, 1);
		CGContextFillRect(context, bounds);
		CGContextSetGrayStrokeColor(context, 0.45, 1);
		for (unsigned i = 4; i <= 12; i += 4)
		{
			CGContextMoveToPoint(context, CGRectGetMaxX(bounds) - i, CGRectGetMaxY(bounds) - 2);
			CGContextAddLineToPoint(context, CGRectGetMaxX(bounds) - 2, CGRectGetMaxY(bounds) - i);
		}
		CGContextStrokePath(context);
		return noErr;
	}
	if (kind == kEventControlHitTest)
		return hiSetPart(event, kControlButtonPart);
	if (kind == kEventControlTrack)
	{
		HIPoint point;
		WindowRef window = HIViewGetWindow(box->view);
		if (window && hiGetPoint(event, &point) == noErr)
		{
			HIPointConvert(&point, kHICoordSpaceView, box->view, kHICoordSpace72DPIGlobal, NULL);
			Point start = { point.y, point.x };
			UInt32 size = GrowWindow(window, start, NULL);
			if (size)
				SizeWindow(window, size & 0xffff, size >> 16, true);
		}
		return hiSetPart(event, 0);
	}
	return eventNotHandledErr;
}

static pthread_once_t registrationOnce = PTHREAD_ONCE_INIT;
static OSStatus registrationStatus;

static void registerScrollView(void)
{
	const EventTypeSpec scrollEvents[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct }, { kEventClassControl, kEventControlBoundsChanged },
		{ kEventClassControl, kEventControlAddedSubControl }, { kEventClassControl, kEventControlRemovingSubControl },
	};
	const EventTypeSpec growEvents[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct }, { kEventClassControl, kEventControlDraw },
		{ kEventClassControl, kEventControlHitTest }, { kEventClassControl, kEventControlTrack },
	};
	registrationStatus = HIObjectRegisterSubclass(kHIScrollViewClassID, kHIViewClassID, 0, scrollEvent,
		GetEventTypeCount(scrollEvents), scrollEvents, NULL, NULL);
	if (!registrationStatus)
		registrationStatus = HIObjectRegisterSubclass(kHIGrowBoxViewClassID, kHIViewClassID, 0, growEvent,
			GetEventTypeCount(growEvents), growEvents, NULL, NULL);
}

static OSStatus createBar(struct ScrollView* view, bool vertical)
{
	Rect bounds = { 0, 0, vertical ? 32 : 15, vertical ? 15 : 32 };
	HIViewRef* bar = vertical ? &view->vertical : &view->horizontal;
	OSStatus status = CreateScrollBarControl(NULL, &bounds, 0, 0, 0, 0, true, scrollBarAction, bar);
	if (!status)
	{
		status = HIViewAddSubview(view->view, *bar);
		if (status)
		{
			DisposeControl(*bar);
			*bar = NULL;
		}
	}
	return status;
}

OSStatus HIScrollViewCreate(OptionBits options, HIViewRef* result)
{
	if (!result)
		return paramErr;
	*result = NULL;
	if (options & ~kHIScrollViewValidOptions)
		return paramErr;
	pthread_once(&registrationOnce, registerScrollView);
	if (registrationStatus)
		return registrationStatus;
	HIViewRef control;
	OSStatus status = hiCreateView(kHIScrollViewClassID, kControlKindHIScrollView, NULL, &control);
	if (status)
		return status;
	struct ScrollView* view = scrollOf(control);
	view->options = options;
	if (options & kHIScrollViewOptionsVertScroll)
		status = createBar(view, true);
	if (!status && (options & kHIScrollViewOptionsHorizScroll))
		status = createBar(view, false);
	if (!status && (options & kHIScrollViewOptionsAllowGrow))
	{
		status = hiCreateView(kHIGrowBoxViewClassID, kControlKindHIGrowBoxView, NULL, &view->grow);
		if (!status)
		{
			status = HIViewAddSubview(control, view->grow);
			CFRelease(view->grow);
			if (status)
				view->grow = NULL;
		}
	}
	if (status)
		CFRelease(control);
	else
	{
		arrangeScrollView(view);
		*result = control;
	}
	return status;
}

OSStatus HIScrollViewSetScrollBarAutoHide(HIViewRef view, Boolean hide)
{
	struct ScrollView* scroll = scrollOf(view);
	if (!scroll)
		return paramErr;
	scroll->autoHide = hide;
	arrangeScrollView(scroll);
	return noErr;
}

Boolean HIScrollViewGetScrollBarAutoHide(HIViewRef view)
{
	struct ScrollView* scroll = scrollOf(view);
	return scroll && scroll->autoHide;
}

static bool scrollDestination(const struct ScrollInfo* info, HIScrollViewAction action, HIPoint* destination)
{
	CGFloat maxX = fmax(0, info->image.width - info->visible.width);
	CGFloat maxY = fmax(0, info->image.height - info->visible.height);
	*destination = info->origin;
	switch (action)
	{
		case kHIScrollViewScrollToTop: destination->y = 0; break;
		case kHIScrollViewScrollToBottom: destination->y = maxY; break;
		case kHIScrollViewScrollToLeft: destination->x = 0; break;
		case kHIScrollViewScrollToRight: destination->x = maxX; break;
		case kHIScrollViewPageUp: destination->y -= info->visible.height; break;
		case kHIScrollViewPageDown: destination->y += info->visible.height; break;
		case kHIScrollViewPageLeft: destination->x -= info->visible.width; break;
		case kHIScrollViewPageRight: destination->x += info->visible.width; break;
		default: return false;
	}
	destination->x = fmax(0, fmin(destination->x, maxX));
	destination->y = fmax(0, fmin(destination->y, maxY));
	return !CGPointEqualToPoint(*destination, info->origin);
}

OSStatus HIScrollViewNavigate(HIViewRef view, HIScrollViewAction action)
{
	struct ScrollView* scroll = scrollOf(view);
	if (!scroll || !action || (action & (action - 1)) || action > kHIScrollViewPageRight)
		return paramErr;
	struct ScrollInfo info;
	OSStatus status = getInfo(scroll, &info);
	HIPoint point;
	return status == noErr && scrollDestination(&info, action, &point) ? scrollTo(scroll, point) : status;
}

Boolean HIScrollViewCanNavigate(HIViewRef view, HIScrollViewAction action)
{
	struct ScrollView* scroll = scrollOf(view);
	struct ScrollInfo info;
	HIPoint point;
	return scroll && getInfo(scroll, &info) == noErr && scrollDestination(&info, action, &point);
}

OSStatus HIGrowBoxViewSetTransparent(HIViewRef view, Boolean transparent)
{
	struct GrowBox* grow = growOf(view);
	if (!grow)
		return paramErr;
	grow->transparent = transparent;
	return HIViewSetNeedsDisplay(view, true);
}

Boolean HIGrowBoxViewIsTransparent(HIViewRef view)
{
	struct GrowBox* grow = growOf(view);
	return grow && grow->transparent;
}
#endif
