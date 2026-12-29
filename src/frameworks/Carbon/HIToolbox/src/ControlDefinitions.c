// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/ControlDefinitions.h>
#include <CarbonCore/MacErrors.h>

#if !__LP64__
OSErr GetBevelButtonMenuHandle(ControlRef inButton, MenuHandle* outHandle)
{
	if (!outHandle)
		return paramErr;
	*outHandle = NULL;
	return (OSErr) GetControlData(inButton, kControlEntireControl, kControlBevelButtonMenuHandleTag, sizeof(*outHandle), outHandle, NULL);
}

OSErr SetBevelButtonTransform(ControlRef inButton, IconTransformType transform)
{
	return (OSErr) SetControlData(inButton, kControlEntireControl, kControlBevelButtonTransformTag, sizeof(transform), &transform);
}

OSErr SetBevelButtonGraphicAlignment(ControlRef inButton, ControlButtonGraphicAlignment inAlign, SInt16 inHOffset, SInt16 inVOffset)
{
	Point offset = { inVOffset, inHOffset };
	OSStatus status = SetControlData(inButton, kControlEntireControl, kControlBevelButtonGraphicAlignTag, sizeof(inAlign), &inAlign);

	if (status == noErr)
		status = SetControlData(inButton, kControlEntireControl, kControlBevelButtonGraphicOffsetTag, sizeof(offset), &offset);
	return (OSErr) status;
}

OSErr SetBevelButtonTextAlignment(ControlRef inButton, ControlButtonTextAlignment inAlign, SInt16 inHOffset)
{
	OSStatus status = SetControlData(inButton, kControlEntireControl, kControlBevelButtonTextAlignTag, sizeof(inAlign), &inAlign);

	if (status == noErr)
		status = SetControlData(inButton, kControlEntireControl, kControlBevelButtonTextOffsetTag, sizeof(inHOffset), &inHOffset);
	return (OSErr) status;
}

OSErr SetBevelButtonTextPlacement(ControlRef inButton, ControlButtonTextPlacement inWhere)
{
	return (OSErr) SetControlData(inButton, kControlEntireControl, kControlBevelButtonTextPlaceTag, sizeof(inWhere), &inWhere);
}

OSErr SetDisclosureTriangleLastValue(ControlRef inTabControl, SInt16 inValue)
{
	return (OSErr) SetControlData(inTabControl, kControlEntireControl, kControlTriangleLastValueTag, sizeof(inValue), &inValue);
}

OSErr GetTabContentRect(ControlRef inTabControl, Rect* outContentRect)
{
	if (!outContentRect)
		return paramErr;
	return (OSErr) GetControlData(inTabControl, kControlEntireControl, kControlTabContentRectTag, sizeof(*outContentRect), outContentRect, NULL);
}

OSErr SetTabEnabled(ControlRef inTabControl, SInt16 inTabToHilite, Boolean inEnabled)
{
	return (OSErr) SetControlData(inTabControl, inTabToHilite, kControlTabEnabledFlagTag, sizeof(inEnabled), &inEnabled);
}

OSStatus CreateDisclosureButtonControl(WindowRef inWindow, const Rect* inBoundsRect, SInt32 inValue, Boolean inAutoToggles, ControlRef* outControl)
{
	return CreateDisclosureTriangleControl(inWindow, inBoundsRect, kControlDisclosureTrianglePointRight, NULL, inValue, false, inAutoToggles, outControl);
}
#endif
