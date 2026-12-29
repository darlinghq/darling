/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "PMInternal.h"
#include <CarbonCore/MixedModeCallable.h>
#include <ColorSyncLegacy/ColorSyncLegacy.h>
#include <QD/QD.h>
#include <limits.h>
#include <math.h>

#define kPrintColorMode CFSTR("com.apple.print.PrintSettings.PMColorMode")
#define kPrintSourceProfile CFSTR("org.darlinghq.print.sourceProfile")

extern CFDataRef ColorSyncProfileCopyData(CFTypeRef profile, CFErrorRef *error);

OSStatus PMGetColorMode(PMPrintSettings printSettings, PMColorMode *colorMode)
{
	if (!colorMode)
		return kPMInvalidParameter;
	CFTypeRef value = NULL;
	OSStatus status = PMPrintSettingsGetValue(printSettings, kPrintColorMode, &value);
	if (status == kPMKeyNotFound) {
		// The PDF path starts in color. Mac OS X 10.14.4 also answers color for settings that never had a
		// mode, but with kPMKeyNotFound, which would make a caller treat the settings as unusable.
		*colorMode = kPMColor;
		return noErr;
	}
	if (status != noErr)
		return status;
	SInt32 mode;
	if (!value || CFGetTypeID(value) != CFNumberGetTypeID() || !CFNumberGetValue(value, kCFNumberSInt32Type, &mode))
		return kPMInvalidParameter;
	*colorMode = (PMColorMode) mode;
	return noErr;
}

OSStatus PMSetColorMode(PMPrintSettings printSettings, PMColorMode colorMode)
{
	if (!PMAsSettings(printSettings))
		return kPMInvalidPrintSettings;
	if (colorMode < kPMBlackAndWhite || colorMode > kPMColorModeSpecialColor)
		return kPMInvalidParameter;
	SInt32 mode = colorMode;
	CFNumberRef n = CFNumberCreate(NULL, kCFNumberSInt32Type, &mode);
	if (!n)
		return memFullErr;
	OSStatus status = PMPrintSettingsSetValue(printSettings, kPrintColorMode, n, false);
	CFRelease(n);
	return status;
}

OSStatus PMSetProfile(PMPrintSettings printSettings, PMTag tag, const CMProfileLocation *profile)
{
	if (!PMAsSettings(printSettings))
		return kPMInvalidPrintSettings;
	if (tag != kPMSourceProfile || !profile)
		return kPMInvalidParameter;
	CMProfileRef ref;
	OSStatus status = CMOpenProfile(&ref, profile);
	if (status != noErr)
		return status;
	CFDataRef bytes = ColorSyncProfileCopyData(ref, NULL);
	CMCloseProfile(ref);
	if (!bytes)
		return kPMInvalidParameter;
	status = PMPrintSettingsSetValue(printSettings, kPrintSourceProfile, bytes, false);
	CFRelease(bytes);
	return status;
}

OSStatus PMSessionEnableColorSync(PMPrintSession printSession)
{
	struct __PMPrintSession *session = PMAsSession(printSession);
	if (!session)
		return kPMInvalidPrintSession;
	session->colorSync = true;
	return noErr;
}

OSStatus PMSessionDisableColorSync(PMPrintSession printSession)
{
	struct __PMPrintSession *session = PMAsSession(printSession);
	if (!session)
		return kPMInvalidPrintSession;
	session->colorSync = false;
	return noErr;
}

OSStatus PMSessionSetIdleProc(PMPrintSession printSession, PMIdleUPP idleProc)
{
	struct __PMPrintSession *session = PMAsSession(printSession);
	if (!session)
		return kPMInvalidPrintSession;
	session->idle = idleProc;
	return noErr;
}

void _PMRunSessionIdleProc(PMPrintSession printSession)
{
	struct __PMPrintSession *session = PMAsSession(printSession);
	if (session && session->idle)
		InvokePMIdleUPP(session->idle);
}

OSStatus PMSessionBeginDocumentNoDialog(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat)
{
	return PMSessionBeginCGDocumentNoDialog(printSession, printSettings, pageFormat);
}

static OSStatus createQuickDrawPage(struct __PMPrintSession *session)
{
	if (session->quickDrawStatus != noErr)
		return session->quickDrawStatus;
	PMRect page = session->quickDrawFrame;
	OSStatus status;
	double width = ceil(page.right - page.left), height = ceil(page.bottom - page.top);
	if (!(width >= 1 && height >= 1 && width < 4096 && height <= SHRT_MAX))
		return kPMValueOutOfRange;
	if (!(page.left >= SHRT_MIN && page.top >= SHRT_MIN && page.right <= SHRT_MAX && page.bottom <= SHRT_MAX))
		return kPMValueOutOfRange;
	Rect bounds = { (short) floor(page.top), (short) floor(page.left), (short) ceil(page.bottom), (short) ceil(page.right) };
	PMColorMode mode;
	status = PMGetColorMode(session->settings, &mode);
	if (status != noErr)
		return status;
	short depth = mode == kPMBlackAndWhite ? 1 : (mode == kPMGray ? 8 : 32);
	GWorldPtr world;
	status = NewGWorld(&world, depth, &bounds, NULL, NULL, 0);
	if (status != noErr)
		return status;

	GetGWorld(&session->savedPort, &session->savedDevice);
	SetGWorld(world, NULL);
	EraseRect(&bounds);
	SetGWorld(session->savedPort, session->savedDevice);
	session->quickDrawPage = world;
	return noErr;
}

OSStatus PMGetGrafPtr(PMPrintContext printContext, GrafPtr *grafPort)
{
	struct __PMPrintSession *session = PMAsSession((PMPrintSession) printContext);
	if (!session)
		return kPMInvalidPrintSession;
	if (!grafPort)
		return kPMInvalidParameter;
	if (!session->inPage)
		return kPMOutOfScope;
	if (!session->quickDrawPage) {
		OSStatus status = createQuickDrawPage(session);
		if (status != noErr)
			return status;
	}
	*grafPort = session->quickDrawPage;
	return noErr;
}

// Remembers where a QuickDraw page of the page that begins goes. Nothing is drawn or allocated here: a
// document that draws with Quartz only must not be covered by an empty QuickDraw page.
void PMPrepareQuickDrawPage(struct __PMPrintSession *session, PMPageFormat format, const PMRect *frame)
{
	PMRect page, paper;
	session->quickDrawStatus = PMGetAdjustedPaperRect(format, &paper);
	if (session->quickDrawStatus != noErr)
		return;
	if (frame) {
		page = *frame;
	} else {
		session->quickDrawStatus = PMGetAdjustedPageRect(format, &page);
		if (session->quickDrawStatus != noErr)
			return;
	}
	struct __PMPageFormat *applied = PMAsPageFormat(format);
	double scale = applied->appliedScale / 100;
	if (applied->hasResolution && applied->appliedResolution > 0)
		scale *= 72 / applied->appliedResolution;
	session->quickDrawFrame = page;
	session->quickDrawDestination = (PMRect) {
		(page.top - paper.top) * scale, (page.left - paper.left) * scale,
		(page.bottom - paper.top) * scale, (page.right - paper.left) * scale
	};
}

void PMDisposeQuickDrawPage(struct __PMPrintSession *session)
{
	if (!session->quickDrawPage)
		return;
	GrafPtr current;
	GetPort(&current);
	if (current == session->quickDrawPage)
		SetGWorld(session->savedPort, session->savedDevice);
	DisposeGWorld(session->quickDrawPage);
	session->quickDrawPage = NULL;
}

OSStatus PMDrawQuickDrawPage(struct __PMPrintSession *session)
{
	CGContextRef raster;
	OSStatus status = QDBeginCGContext(session->quickDrawPage, &raster);
	if (status != noErr)
		return status;
	CGImageRef image = CGBitmapContextCreateImage(raster);
	QDEndCGContext(session->quickDrawPage, &raster);
	if (!image)
		return memFullErr;

	if (session->colorSync) {
		CFTypeRef data;
		if (PMPrintSettingsGetValue(session->settings, kPrintSourceProfile, &data) == noErr) {
			CGColorSpaceRef space = CGColorSpaceCreateWithICCData(data);
			CGImageRef described = space ? CGImageCreateCopyWithColorSpace(image, space) : NULL;
			if (space)
				CGColorSpaceRelease(space);
			if (described) {
				CGImageRelease(image);
				image = described;
			}
		}
	}

	CGRect box = CGContextGetClipBoundingBox(session->context);
	PMRect dest = session->quickDrawDestination;
	CGContextDrawImage(session->context, CGRectMake(dest.left, CGRectGetMaxY(box) - dest.bottom,
		dest.right - dest.left, dest.bottom - dest.top), image);
	CGImageRelease(image);
	return noErr;
}
#endif
