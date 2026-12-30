/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include "HIViewPrivate.h"
#include <HIToolbox/ControlDefinitions.h>
#include <CoreText/CoreText.h>
#include <HIToolbox/HITheme.h>
#include <CarbonCore/MacMemory.h>
#include <HIServices/Icons.h>
#include <LaunchServices/IconsCore.h>
#include <pthread.h>

struct Segment {
	HISegmentBehavior behavior;
	OptionBits attributes;
	SInt32 value;
	UInt32 command;
	bool disabled, fixedWidth;
	float width;
	CFStringRef label;
	HIViewImageContentInfo image;
};

struct SegmentedView {
	HIViewRef view;
	struct Segment* segments;
	UInt32 count;
};

static struct SegmentedView* segmentedView(HIViewRef view)
{
	return HIObjectDynamicCast((HIObjectRef) view, kHISegmentedViewClassID);
}

static struct Segment* segmentAt(struct SegmentedView* view, UInt32 index)
{
	return view && index && index <= view->count ? &view->segments[index - 1] : NULL;
}

static void releaseImage(HIViewImageContentInfo* image)
{
	if (image->contentType == kControlContentCGImageRef)
		CGImageRelease(image->u.imageRef);
	else if (image->contentType == kControlContentIconRef)
		ReleaseIconRef(image->u.iconRef);
	else if (image->contentType == kHIViewContentIconSuiteRef)
		DisposeIconSuite(image->u.iconSuite, true);
}

static void releaseSegment(struct Segment* segment)
{
	if (segment->label)
		CFRelease(segment->label);
	releaseImage(&segment->image);
}

static CTLineRef labelLine(CFStringRef label)
{
	if (!label)
		return NULL;
	CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSmallSystem, 0, NULL);
	if (!font)
		return NULL;
	const void* keys[] = { kCTFontAttributeName, kCTForegroundColorFromContextAttributeName };
	const void* values[] = { font, kCFBooleanTrue };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef text = attributes ? CFAttributedStringCreate(NULL, label, attributes) : NULL;
	CTLineRef line = text ? CTLineCreateWithAttributedString(text) : NULL;
	if (text)
		CFRelease(text);
	if (attributes)
		CFRelease(attributes);
	CFRelease(font);
	return line;
}

static CGFloat segmentWidth(const struct Segment* segment)
{
	if (segment->fixedWidth)
		return segment->width;
	CTLineRef line = labelLine(segment->label);
	CGFloat width = line ? ceil(CTLineGetTypographicBounds(line, NULL, NULL, NULL)) : 0;
	if (line)
		CFRelease(line);
	if (segment->image.contentType != kControlNoContent)
		width += width ? 20 : 16;
	return width;
}

static CGFloat segmentScale(const struct SegmentedView* view, CGFloat width)
{
	CGFloat sum = 0;
	for (UInt32 i = 0; i < view->count; i++)
		sum += segmentWidth(&view->segments[i]) + 14;
	return sum > 0 ? width / sum : 0;
}

static ControlPartCode partAt(struct SegmentedView* view, HIPoint point)
{
	HIRect bounds;
	HIViewGetBounds(view->view, &bounds);
	if (!CGRectContainsPoint(bounds, point))
		return 0;
	CGFloat scale = segmentScale(view, bounds.size.width), end = bounds.origin.x;
	for (UInt32 i = 0; i < view->count; i++)
	{
		end += (segmentWidth(&view->segments[i]) + 14) * scale;
		if (point.x < end || i + 1 == view->count)
			return view->segments[i].disabled ? 0 : i + 1;
	}
	return 0;
}

static OSStatus drawSegments(struct SegmentedView* view, EventRef event)
{
	CGContextRef context;
	OSStatus status = GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
		sizeof(context), NULL, &context);
	if (status != noErr || !context)
		return eventNotHandledErr;
	HIRect bounds;
	HIViewGetBounds(view->view, &bounds);
	CGFloat scale = segmentScale(view, bounds.size.width), x = bounds.origin.x;
	const bool enabled = IsControlEnabled(view->view);
	for (UInt32 i = 0; i < view->count; i++)
	{
		const struct Segment* segment = &view->segments[i];
		CGFloat width = (segmentWidth(segment) + 14) * scale;
		// whole points, so that the separators are all one line wide
		HIRect box = CGRectMake(floor(x), bounds.origin.y, floor(x + width) - floor(x), bounds.size.height);
		const bool disabled = segment->disabled || !enabled;
		// The bezel of the Appearance Manager's segments, 20 points high; a segment covers the line of the one before it
		HIRect bezel = CGRectInset(box, 0, box.size.height > 20 ? floor((box.size.height - 20) / 2) : 0);
		if (i)
		{
			bezel.origin.x -= 1;
			bezel.size.width += 1;
		}
		HIThemeSegmentDrawInfo info = { .version = 0,
			.state = disabled ? kThemeStateUnavailable : kThemeStateActive,
			// (a selected segment that is disabled is shaded below, without the accent colour)
			.value = segment->value && !disabled ? kThemeButtonOn : kThemeButtonOff,
			.size = kHIThemeSegmentSizeNormal, .kind = kHIThemeSegmentKindNormal,
			.position = view->count == 1 ? kHIThemeSegmentPositionOnly : !i ? kHIThemeSegmentPositionFirst :
				i == view->count - 1 ? kHIThemeSegmentPositionLast : kHIThemeSegmentPositionMiddle };
		CGContextSaveGState(context);
		HIThemeDrawSegment(&bezel, &info, context, kHIThemeOrientationNormal);
		if (disabled && segment->value)
		{
			CGContextSetGrayFillColor(context, 0, 0.1);
			CGContextFillRect(context, CGRectInset(bezel, 1, 1));
		}
		CGContextClipToRect(context, box);

		CTLineRef line = labelLine(segment->label);
		CGFloat ascent = 0, descent = 0;
		CGFloat textWidth = line ? CTLineGetTypographicBounds(line, &ascent, &descent, NULL) : 0;
		CGFloat iconWidth = segment->image.contentType == kControlNoContent ? 0 : 16;
		CGFloat gap = iconWidth && textWidth ? 4 : 0;
		CGFloat left = CGRectGetMidX(box) - (textWidth + iconWidth + gap) / 2;
		HIRect icon = CGRectMake(left, CGRectGetMidY(box) - 8, 16, 16);
		CGContextSetAlpha(context, disabled ? 0.4 : 1);
		if (segment->image.contentType == kControlContentCGImageRef)
			HIViewDrawCGImage(context, &icon, segment->image.u.imageRef);
		else if (segment->image.contentType == kControlContentIconRef)
			PlotIconRefInContext(context, &icon, kAlignNone, kTransformNone, NULL, 0, segment->image.u.iconRef);
		else if (segment->image.contentType == kHIViewContentIconSuiteRef)
		{
			IconFamilyHandle family;
			if (IconSuiteToIconFamily(segment->image.u.iconSuite, kSelectorAllAvailableData, &family) == noErr)
			{
				IconRef iconRef;
				Size size = GetHandleSize((Handle) family);
				HLock((Handle) family);
				if (GetIconRefFromIconFamilyPtr(*family, size, &iconRef) == noErr)
				{
					PlotIconRefInContext(context, &icon, kAlignNone, kTransformNone, NULL, 0, iconRef);
					ReleaseIconRef(iconRef);
				}
				DisposeHandle((Handle) family);
			}
		}
		if (line)
		{
			// white on the accent colour of a selected segment
			CGContextSetGrayFillColor(context, segment->value && !disabled ? 1 : 0.08, 1);
			CGContextSetTextMatrix(context, CGAffineTransformMakeScale(1, -1));
			CGContextSetTextPosition(context, left + iconWidth + gap, CGRectGetMidY(box) + (ascent - descent) / 2);
			CTLineDraw(line, context);
			CFRelease(line);
		}
		CGContextRestoreGState(context);
		x += width;
	}
	return noErr;
}

static OSStatus segmentEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct SegmentedView* view = data;
	UInt32 kind = GetEventKind(event);
	if (GetEventClass(event) == kEventClassHIObject)
	{
		if (kind == kEventHIObjectConstruct)
		{
			void* storage;
			HIViewRef control;
			OSStatus status = hiConstructStorage(event, sizeof(*view), &storage, &control);
			if (status == noErr)
				((struct SegmentedView*) storage)->view = control;
			return status;
		}
		if (kind == kEventHIObjectDestruct)
		{
			for (UInt32 i = 0; i < view->count; i++)
				releaseSegment(&view->segments[i]);
			free(view->segments);
			free(view);
			return noErr;
		}
	}
	if (kind == kEventControlDraw)
		return drawSegments(view, event);
	if (kind == kEventControlHitTest || kind == kEventControlTrack)
	{
		HIPoint location;
		if (hiGetPoint(event, &location) != noErr)
			return eventNotHandledErr;
		ControlPartCode part = partAt(view, location);
		if (kind == kEventControlTrack && part)
		{
			Point point;
			MouseTrackingResult tracking;
			HIViewRef held = (HIViewRef) CFRetain(view->view);
			do
			{
				if (TrackMouseLocation((GrafPtr) -1, &point, &tracking) != noErr)
				{
					CFRelease(held);
					return hiSetPart(event, 0);
				}
			} while (tracking != kMouseTrackingMouseUp && tracking != kMouseTrackingUserCancelled);
			location = CGPointMake(point.h, point.v);
			HIPointConvert(&location, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceView, view->view);
			if (tracking != kMouseTrackingMouseUp || partAt(view, location) != part)
				part = 0;
			CFRelease(held);
		}
		return hiSetPart(event, part);
	}
	if (kind == kEventControlHit)
	{
		ControlPartCode index;
		if (GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(index), NULL, &index) != noErr)
			return eventNotHandledErr;
		struct Segment* segment = segmentAt(view, index);
		if (!segment || segment->disabled)
			return eventNotHandledErr;
		if (segment->behavior == kHISegmentBehaviorToggles)
			segment->value = !segment->value;
		else if (segment->behavior == kHISegmentBehaviorRadio)
		{
			for (UInt32 i = 0; i < view->count; i++)
			{
				if (view->segments[i].behavior == kHISegmentBehaviorRadio)
					view->segments[i].value = &view->segments[i] == segment;
			}
		}
		else if (segment->behavior == kHISegmentBehaviorSticky)
			segment->value = 1;
		HIViewSetNeedsDisplay(view->view, true);
		return hiSendCommand(view->view, segment->command, segment->attributes & kHISegmentSendCmdToUserFocus);
	}
	return eventNotHandledErr;
}

static pthread_once_t registrationOnce = PTHREAD_ONCE_INIT;
static OSStatus registrationStatus;

static void registerSegmentedView(void)
{
	const EventTypeSpec events[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct }, { kEventClassControl, kEventControlDraw },
		{ kEventClassControl, kEventControlHitTest }, { kEventClassControl, kEventControlTrack },
		{ kEventClassControl, kEventControlHit },
	};
	registrationStatus = HIObjectRegisterSubclass(kHISegmentedViewClassID, kHIViewClassID, 0,
		segmentEvent, GetEventTypeCount(events), events, NULL, NULL);
}

OSStatus HISegmentedViewCreate(const HIRect* inBounds, HIViewRef* outRef)
{
	pthread_once(&registrationOnce, registerSegmentedView);
	return registrationStatus ? registrationStatus : hiCreateView(kHISegmentedViewClassID, kHISegmentedViewKind, inBounds, outRef);
}

OSStatus HISegmentedViewSetSegmentCount(HIViewRef inSegmentedView, UInt32 inSegmentCount)
{
	struct SegmentedView* view = segmentedView(inSegmentedView);
	if (!view || inSegmentCount > INT16_MAX)
		return paramErr;
	struct Segment* entries = inSegmentCount ? calloc(inSegmentCount, sizeof(*entries)) : NULL;
	if (inSegmentCount && !entries)
		return memFullErr;
	UInt32 keep = view->count < inSegmentCount ? view->count : inSegmentCount;
	for (UInt32 i = 0; i < keep; i++)
		entries[i] = view->segments[i];
	for (UInt32 i = keep; i < view->count; i++)
		releaseSegment(&view->segments[i]);
	// GUESS: a newly added segment is enabled and momentary.
	for (UInt32 i = keep; i < inSegmentCount; i++)
		entries[i].behavior = kHISegmentBehaviorMomentary;
	free(view->segments);
	view->segments = entries;
	view->count = inSegmentCount;
	return HIViewSetNeedsDisplay(inSegmentedView, true);
}

UInt32 HISegmentedViewGetSegmentCount(HIViewRef inSegmentedView)
{
	struct SegmentedView* view = segmentedView(inSegmentedView);
	return view ? view->count : 0;
}

OSStatus HISegmentedViewSetSegmentBehavior(HIViewRef view, UInt32 index, HISegmentBehavior behavior)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || behavior < kHISegmentBehaviorMomentary || behavior > kHISegmentBehaviorSticky)
		return paramErr;
	segment->behavior = behavior;
	return noErr;
}

HISegmentBehavior HISegmentedViewGetSegmentBehavior(HIViewRef view, UInt32 index)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	return segment ? segment->behavior : 0;
}

OSStatus HISegmentedViewChangeSegmentAttributes(HIViewRef view, UInt32 index, OptionBits set, OptionBits clear)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || ((set | clear) & ~kHISegmentSendCmdToUserFocus))
		return paramErr;
	segment->attributes = (segment->attributes | set) & ~clear;
	return noErr;
}

OptionBits HISegmentedViewGetSegmentAttributes(HIViewRef view, UInt32 index)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	return segment ? segment->attributes : 0;
}

OSStatus HISegmentedViewSetSegmentValue(HIViewRef view, UInt32 index, SInt32 value)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment)
		return paramErr;
	segment->value = value;
	return HIViewSetNeedsDisplay(view, true);
}

SInt32 HISegmentedViewGetSegmentValue(HIViewRef view, UInt32 index)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	return segment ? segment->value : 0;
}

OSStatus HISegmentedViewSetSegmentEnabled(HIViewRef view, UInt32 index, Boolean enabled)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment)
		return paramErr;
	segment->disabled = !enabled;
	return HIViewSetNeedsDisplay(view, true);
}

Boolean HISegmentedViewIsSegmentEnabled(HIViewRef view, UInt32 index)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	return segment && !segment->disabled;
}

OSStatus HISegmentedViewSetSegmentCommand(HIViewRef view, UInt32 index, UInt32 command)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment)
		return paramErr;
	segment->command = command;
	return noErr;
}

UInt32 HISegmentedViewGetSegmentCommand(HIViewRef view, UInt32 index)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	return segment ? segment->command : 0;
}

OSStatus HISegmentedViewSetSegmentLabel(HIViewRef view, UInt32 index, CFStringRef label)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || (label && CFGetTypeID(label) != CFStringGetTypeID()))
		return paramErr;
	CFStringRef copy = label ? CFStringCreateCopy(NULL, label) : NULL;
	if (label && !copy)
		return memFullErr;
	if (segment->label)
		CFRelease(segment->label);
	segment->label = copy;
	return HIViewSetNeedsDisplay(view, true);
}

OSStatus HISegmentedViewCopySegmentLabel(HIViewRef view, UInt32 index, CFStringRef* label)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || !label)
		return paramErr;
	*label = segment->label ? CFRetain(segment->label) : NULL;
	return noErr;
}

OSStatus HISegmentedViewSetSegmentContentWidth(HIViewRef view, UInt32 index, Boolean automatic, float width)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || (!automatic && (!isfinite(width) || width < 0)))
		return paramErr;
	segment->fixedWidth = !automatic;
	segment->width = automatic ? 0 : width;
	return HIViewSetNeedsDisplay(view, true);
}

float HISegmentedViewGetSegmentContentWidth(HIViewRef view, UInt32 index, Boolean* automatic)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (automatic)
		*automatic = segment && !segment->fixedWidth;
	return segment ? segmentWidth(segment) : 0;
}

static OSStatus retainImage(HIViewImageContentInfo* image)
{
	switch (image->contentType)
	{
		case kControlNoContent:
			return noErr;
		case kControlContentCGImageRef:
			if (!image->u.imageRef || CFGetTypeID(image->u.imageRef) != CGImageGetTypeID())
				return paramErr;
			CGImageRetain(image->u.imageRef);
			return noErr;
		case kControlContentIconRef:
			return image->u.iconRef ? AcquireIconRef(image->u.iconRef) : paramErr;
		case kHIViewContentIconSuiteRef:
		{
			if (!image->u.iconSuite)
				return paramErr;
			IconFamilyHandle family;
			OSStatus status = IconSuiteToIconFamily(image->u.iconSuite, kSelectorAllAvailableData, &family);
			if (status == noErr)
			{
				status = IconFamilyToIconSuite(family, kSelectorAllAvailableData, &image->u.iconSuite);
				DisposeHandle((Handle) family);
			}
			return status;
		}
		default:
			return paramErr;
	}
}

OSStatus HISegmentedViewSetSegmentImage(HIViewRef view, UInt32 index, const HIViewImageContentInfo* image)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || !image)
		return paramErr;
	HIViewImageContentInfo copy = *image;
	OSStatus status = retainImage(&copy);
	if (status != noErr)
		return status;
	releaseImage(&segment->image);
	segment->image = copy;
	return HIViewSetNeedsDisplay(view, true);
}

HIViewImageContentType HISegmentedViewGetSegmentImageContentType(HIViewRef view, UInt32 index)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	return segment ? segment->image.contentType : kControlNoContent;
}

OSStatus HISegmentedViewCopySegmentImage(HIViewRef view, UInt32 index, HIViewImageContentInfo* image)
{
	struct Segment* segment = segmentAt(segmentedView(view), index);
	if (!segment || !image)
		return paramErr;
	HIViewImageContentInfo copy = segment->image;
	OSStatus status = retainImage(&copy);
	if (status == noErr)
		*image = copy;
	return status;
}
#endif
