/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ATSInternal.h"
#include <string.h>

#ifndef __LP64__
#include <CarbonCore/Resources.h>
#include <QD/Fonts.h>
#endif

// The descriptor's face and backing data are already used by the Core Text font manager.
extern int KTFontDescriptorGetFaceIndex(CTFontDescriptorRef descriptor);
extern CFDataRef KTFontDescriptorGetFontData(CTFontDescriptorRef descriptor);

static UInt16 read16(const UInt8 *bytes)
{
	return (UInt16) (bytes[0] << 8 | bytes[1]);
}

static UInt32 read32(const UInt8 *bytes)
{
	return (UInt32) read16(bytes) << 16 | read16(bytes + 2);
}

static OSStatus copyDirectory(ATSFontRef id, CFDataRef *directory)
{
	CTFontDescriptorRef descriptor = ATSFontCopyDescriptorFromID(id);
	if (!descriptor)
		return kATSInvalidFontAccess;
	int index = KTFontDescriptorGetFaceIndex(descriptor);
	CFDataRef data = KTFontDescriptorGetFontData(descriptor);
	if (data) {
		CFRetain(data);
	} else {
		CFURLRef url = CTFontDescriptorCopyAttribute(descriptor, kCTFontURLAttribute);
		if (url) {
			CFURLCreateDataAndPropertiesFromResource(NULL, url, &data, NULL, NULL, NULL);
			CFRelease(url);
		}
	}
	CFRelease(descriptor);
	if (!data)
		return kATSInvalidFontTableAccess;

	const UInt8 *bytes = CFDataGetBytePtr(data);
	size_t size = (size_t) CFDataGetLength(data), offset = 0;
	OSStatus status = kATSInvalidFontTableAccess;
	if (size >= 12 && read32(bytes) == 'ttcf') {
		UInt32 faces = read32(bytes + 8);
		if (index < 0 || (UInt32) index >= faces || (size_t) index >= (size - 12) / 4)
			goto finish;
		offset = read32(bytes + 12 + (size_t) index * 4);
	}
	if (offset > size || size - offset < 12)
		goto finish;
	UInt32 tag = read32(bytes + offset);
	if (tag != 0x00010000 && tag != 'true' && tag != 'typ1' && tag != 'OTTO')
		goto finish;
	size_t length = 12 + (size_t) read16(bytes + offset + 4) * 16;
	if (length > size - offset)
		goto finish;
	*directory = CFDataCreate(NULL, bytes + offset, (CFIndex) length);
	status = *directory ? noErr : memFullErr;

finish:
	CFRelease(data);
	return status;
}

static void copyBytes(const void *src, ByteCount size, ByteCount capacity, void *buffer, ByteCount *actual)
{
	ByteCount count = buffer && size > capacity ? capacity : size;
	if (buffer && count)
		memcpy(buffer, src, (size_t) count);
	*actual = count;
}

OSStatus ATSFontGetTableDirectory(ATSFontRef iFont, ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize)
{
	if (!oSize)
		return paramErr;
	CFDataRef directory;
	OSStatus status = copyDirectory(iFont, &directory);
	if (status != noErr)
		return status;
	copyBytes(CFDataGetBytePtr(directory), (ByteCount) CFDataGetLength(directory), iBufferSize, ioBuffer, oSize);
	CFRelease(directory);
	return noErr;
}

#ifndef __LP64__
OSStatus FMGetFontTableDirectory(FMFont iFont, ByteCount iLength, void *iBuffer, ByteCount *oActualLength)
{
	return ATSFontGetTableDirectory(iFont, iLength, iBuffer, oActualLength);
}

OSStatus FMGetFontFormat(FMFont iFont, FourCharCode *oFormat)
{
	if (!oFormat)
		return paramErr;
	if (!ATSFontIDIsActive(iFont))
		return kFMInvalidFontErr;
	ByteCount size;
	if (ATSFontGetTable(iFont, 'glyf', 0, 0, NULL, &size) == noErr)
		*oFormat = kFMTrueTypeFontTechnology;
	else if (ATSFontGetTable(iFont, 'CFF ', 0, 0, NULL, &size) == noErr ||
			ATSFontGetTable(iFont, 'CFF2', 0, 0, NULL, &size) == noErr)
		*oFormat = kFMPostScriptFontTechnology;
	else
		return kFMFontTableAccessErr;
	return noErr;
}

#endif

OSStatus ATSFontGetVerticalMetrics(ATSFontRef iFont, ATSOptionFlags iOptions, ATSFontMetrics *oMetrics)
{
	if (!oMetrics)
		return paramErr;
	UInt8 vertical[36], head[20];
	ByteCount length;
	OSStatus status = ATSFontGetTable(iFont, 'vhea', 0, sizeof(vertical), vertical, &length);
	if (status != noErr)
		return status;
	if (length != sizeof(vertical) ||
			ATSFontGetTable(iFont, 'head', 0, sizeof(head), head, &length) != noErr || length != sizeof(head))
		return kATSInvalidFontTableAccess;
	UInt16 units = read16(head + 18);
	if (!units)
		return kATSInvalidFontTableAccess;
	status = ATSFontGetHorizontalMetrics(iFont, iOptions, oMetrics);
	if (status != noErr)
		return status;

	oMetrics->ascent = (SInt16) read16(vertical + 4) / (Float32) units;
	oMetrics->descent = (SInt16) read16(vertical + 6) / (Float32) units;
	oMetrics->leading = (SInt16) read16(vertical + 8) / (Float32) units;
	oMetrics->maxAdvanceWidth = read16(vertical + 10) / (Float32) units;
	oMetrics->minLeftSideBearing = (SInt16) read16(vertical + 12) / (Float32) units;
	oMetrics->minRightSideBearing = (SInt16) read16(vertical + 14) / (Float32) units;
	oMetrics->avgAdvanceWidth = 0; // The OpenType vertical header has no average advance.
	return noErr;
}

#ifndef __LP64__
OSStatus FMGetFontFamilyResource(FMFontFamily iFontFamily, FMFontStyle iFontStyle, FMFontSize iFontSize,
		ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize)
{
	if (!oSize)
		return paramErr;
	Handle resource = GetResource('FOND', iFontFamily);
	if (!resource)
		return resNotFound;
	Size size = GetHandleSize(resource);
	if (size < 0 || !*resource)
		return resNotFound;
	SInt8 state = HGetState(resource);
	HLock(resource);
	copyBytes(*resource, (ByteCount) size, iBufferSize, ioBuffer, oSize);
	HSetState(resource, state);
	return noErr;
}

OSStatus ATSFontGetFontFamilyResource(ATSFontRef iFont, ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize)
{
	FMFontFamily family;
	FMFontStyle style;
	OSStatus status = FMGetFontFamilyInstanceFromFont(iFont, &family, &style);
	return status == noErr ? FMGetFontFamilyResource(family, style, 0, iBufferSize, ioBuffer, oSize) : status;
}
#endif
