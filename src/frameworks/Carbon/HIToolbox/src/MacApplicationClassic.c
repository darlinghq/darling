/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/MacApplication.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/CarbonEvents.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Script.h>
#include <pthread.h>
#include <stdlib.h>
#include <limits.h>
#include "HIToolboxInternal.h"
#include "HIObjectInternal.h"

static pthread_once_t applicationOnce = PTHREAD_ONCE_INIT;
static HIObjectRef application;

// The process object receives events through the existing application target.
static OSStatus applicationConstruct(EventHandlerCallRef call, EventRef event, void* data)
{
	HIObjectRef object;
	OSStatus status = GetEventParameter(event, kEventParamHIObjectInstance, typeHIObjectRef, NULL,
		sizeof(object), NULL, &object);
	if (status != noErr)
		return status;
	void* instance = object;
	return SetEventParameter(event, kEventParamHIObjectInstance, typeVoidPtr, sizeof(instance), &instance);
}

static void createApplicationObject(void)
{
	// GUESS: name the process object using the spelling of this API's class.
	CFStringRef identifier = CFSTR("com.apple.HIApplication");
	if (HIObjectRegisterSubclass(identifier, NULL, 0, applicationConstruct, 0, NULL, NULL, NULL) == noErr &&
		HIObjectCreate(identifier, NULL, &application) == noErr)
		_HIObjectAdoptEventTarget(application, GetApplicationEventTarget());
}

HIObjectRef HIApplicationGetCurrent(void)
{
	pthread_once(&applicationOnce, createApplicationObject);
	return application;
}

ScriptCode GetApplicationScript(void)
{
	return (ScriptCode) GetScriptManagerVariable(smSysScript);
}

// The window system provides no application Dock tile to draw or restore.
OSStatus SetApplicationDockTileImage(CGImageRef inImage)
{
	return inImage ? unimpErr : paramErr;
}

OSStatus OverlayApplicationDockTileImage(CGImageRef inImage)
{
	return inImage ? unimpErr : paramErr;
}

OSStatus RestoreApplicationDockTileImage(void)
{
	return unimpErr;
}

CGContextRef BeginCGContextForApplicationDockTile(void)
{
	return NULL;
}

void EndCGContextForApplicationDockTile(CGContextRef inContext)
{
	// No drawing context was opened by BeginCGContextForApplicationDockTile.
}

CGrafPtr BeginQDContextForApplicationDockTile(void)
{
	return NULL;
}

void EndQDContextForApplicationDockTile(CGrafPtr inContext)
{
	// No drawing port was opened by BeginQDContextForApplicationDockTile.
}

static bool pixMapBounds(PixMapHandle map, Rect* bounds)
{
	if (!map || !*map || !GetPixBaseAddr(map))
		return false;
	*bounds = (*map)->bounds;
	int width = bounds->right - bounds->left;
	int depth = GetPixDepth(map);

	if (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16 && depth != 32)
		return false;
	return width > 0 && bounds->bottom > bounds->top && GetPixRowBytes(map) >= (width * depth + 7) / 8;
}

static OSStatus copyPixMap(PixMapHandle map, const Rect* input, const Rect* output, UInt8* bytes, SInt32 rowBytes)
{
	GWorldPtr world;
	OSStatus status = NewGWorldFromPtr(&world, k32ARGBPixelFormat, output, NULL, NULL, 0, (Ptr) bytes, rowBytes);
	if (status != noErr)
		return status;
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(world, NULL);
	CopyBits((const BitMap*) *map, GetPortBitMapForCopyBits(world), input, output, srcCopy, NULL);
	_HIRestorePortAndDevice(savedPort, savedDevice);
	DisposeGWorld(world);
	return noErr;
}

OSStatus CreateCGImageFromPixMaps(PixMapHandle inImage, PixMapHandle inMask, CGImageRef* outImage)
{
	if (!outImage)
		return paramErr;
	*outImage = NULL;
	Rect source, mask;
	if (!pixMapBounds(inImage, &source) || (inMask && !pixMapBounds(inMask, &mask)))
		return paramErr;

	int width = source.right - source.left, height = source.bottom - source.top;
	if (width > INT16_MAX || height > INT16_MAX || (size_t) width * 4 > LONG_MAX / height)
		return paramErr;
	if (inMask && (width != mask.right - mask.left || height != mask.bottom - mask.top))
		return paramErr;
	Rect output = { 0, 0, height, width };
	size_t rowBytes = (size_t) width * 4, length = rowBytes * height;
	UInt8* image = calloc(1, length);
	UInt8* alpha = inMask ? calloc(1, length) : NULL;
	OSStatus status = image && (!inMask || alpha) ? noErr : memFullErr;

	if (status == noErr)
		status = copyPixMap(inImage, &source, &output, image, rowBytes);
	if (status == noErr && inMask)
	{
		status = copyPixMap(inMask, &mask, &output, alpha, rowBytes);
		if (status == noErr)
		{
			// QuickDraw's black mask pixels are opaque.
			for (size_t i = 0; i < length; i += 4)
			{
				unsigned brightness = (77 * alpha[i + 1] + 150 * alpha[i + 2] + 29 * alpha[i + 3] + 128) >> 8;
				image[i] = 255 - brightness;
				for (size_t channel = 1; channel < 4; channel++)
					image[i + channel] = (image[i + channel] * image[i] + 127) / 255;
			}
		}
	}
	free(alpha);
	if (status == noErr)
	{
		CFDataRef data = CFDataCreate(NULL, image, length);
		CGDataProviderRef provider = data ? CGDataProviderCreateWithCFData(data) : NULL;
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		if (provider && space)
		{
			CGBitmapInfo info = kCGBitmapByteOrder32Big | (inMask ? kCGImageAlphaPremultipliedFirst : kCGImageAlphaNoneSkipFirst);
			*outImage = CGImageCreate(width, height, 8, 32, rowBytes, space, info, provider, NULL, false,
				kCGRenderingIntentDefault);
		}
		if (space)
			CGColorSpaceRelease(space);
		if (provider)
			CGDataProviderRelease(provider);
		if (data)
			CFRelease(data);
		if (!*outImage)
			status = memFullErr;
	}
	free(image);
	return status;
}


static WindowRef aboutWindow;

static OSStatus forgetAboutWindow(EventHandlerCallRef call, EventRef event, void* data)
{
	aboutWindow = NULL;
	return eventNotHandledErr;
}

static CFStringRef aboutText(CFDictionaryRef options, CFBundleRef bundle, CFStringRef key, CFStringRef bundleKey)
{
	CFTypeRef value = options ? CFDictionaryGetValue(options, key) : NULL;
	if (value && CFGetTypeID(value) == CFStringGetTypeID())
		return CFRetain(value);

	CFTypeRef table = options ? CFDictionaryGetValue(options, kHIAboutBoxStringFileKey) : NULL;
	if (bundle && table && CFGetTypeID(table) == CFStringGetTypeID())
	{
		CFStringRef text = CFBundleCopyLocalizedString(bundle, key, key, table);
		if (text && !CFEqual(text, key))
			return text;
		if (text)
			CFRelease(text);
	}
	value = bundle && bundleKey ? CFBundleGetValueForInfoDictionaryKey(bundle, bundleKey) : NULL;
	return value && CFGetTypeID(value) == CFStringGetTypeID() ? CFRetain(value) : NULL;
}

OSStatus HIAboutBox(CFDictionaryRef inOptions)
{
	if (inOptions && CFGetTypeID(inOptions) != CFDictionaryGetTypeID())
		return paramErr;
	if (aboutWindow)
	{
		SelectWindow(aboutWindow);
		return noErr;
	}

	CFBundleRef bundle = CFBundleGetMainBundle();
	CFStringRef text[] = {
		aboutText(inOptions, bundle, kHIAboutBoxNameKey, CFSTR("CFBundleDisplayName")),
		aboutText(inOptions, bundle, kHIAboutBoxVersionKey, CFSTR("CFBundleShortVersionString")),
		aboutText(inOptions, bundle, kHIAboutBoxCopyrightKey, CFSTR("NSHumanReadableCopyright")),
		aboutText(inOptions, bundle, kHIAboutBoxDescriptionKey, NULL),
	};
	if (!text[0])
	{
		text[0] = aboutText(NULL, bundle, kHIAboutBoxNameKey, CFSTR("CFBundleName"));
		if (!text[0])
			text[0] = CFRetain(CFSTR("About"));
	}

	WindowRef window = NULL;
	Rect bounds = { 0, 0, 164, 360 };
	OSStatus status = CreateNewWindow(kDocumentWindowClass,
		kWindowCompositingAttribute | kWindowCloseBoxAttribute | kWindowStandardHandlerAttribute, &bounds, &window);
	if (status == noErr)
		status = SetWindowTitleWithCFString(window, text[0]);

	short top = 14;
	for (size_t i = 0; i < sizeof(text) / sizeof(*text) && status == noErr; i++)
	{
		if (!text[i])
			continue;
		Rect row = { top, 18, top + (i == 3 ? 68 : 24), 342 };
		ControlRef label;
		status = CreateStaticTextControl(window, &row, text[i], NULL, &label);
		top = row.bottom;
	}
	if (status == noErr)
	{
		const EventTypeSpec closed = { kEventClassWindow, kEventWindowClosed };
		status = InstallEventHandler(GetWindowEventTarget(window), forgetAboutWindow, 1, &closed, NULL, NULL);
	}
	if (status == noErr)
	{
		aboutWindow = window;
		RepositionWindow(window, NULL, kWindowCenterOnMainScreen);
		ShowWindow(window);
		SelectWindow(window);
	}
	else if (window)
		DisposeWindow(window);
	for (size_t i = 0; i < sizeof(text) / sizeof(*text); i++)
	{
		if (text[i])
			CFRelease(text[i]);
	}
	return status;
}
#endif

#include <HIToolbox/MacApplication.h>
#include <CarbonCore/MacErrors.h>

OSStatus HISearchWindowShow(CFStringRef inSearchString, OptionBits inFlags)
{
	// There is no system search window.
	return unimpErr;
}
