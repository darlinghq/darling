/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "ATSInternal.h"
#include <QD/ATSUnicodeFonts.h>
#include <CarbonCore/MacErrors.h>

static UInt16 read16(const UInt8 *bytes)
{
	return (UInt16) (bytes[0] << 8 | bytes[1]);
}

static UInt32 read32(const UInt8 *bytes)
{
	return (UInt32) read16(bytes) << 16 | read16(bytes + 2);
}

static OSStatus copyTrack(ATSUFontID id, ATSUVerticalCharacterType orientation,
		CFDataRef *table, size_t *trackOffset, ItemCount *count)
{
	if (orientation != kATSUStronglyHorizontal && orientation != kATSUStronglyVertical)
		return paramErr;
	CTFontDescriptorRef descriptor = ATSFontCopyDescriptorFromID(id);
	if (!descriptor)
		return kATSUInvalidFontErr;
	CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, 12, NULL);
	CFRelease(descriptor);
	*table = font ? CTFontCopyTable(font, 'trak', kCTFontTableOptionNoOptions) : NULL;
	if (font) CFRelease(font);
	*count = 0;
	if (!*table)
		return noErr;

	size_t size = (size_t) CFDataGetLength(*table);
	const UInt8 *bytes = CFDataGetBytePtr(*table);
	if (size < 12)
		return kATSInvalidFontTableAccess;
	size_t offset = read16(bytes + (orientation == kATSUStronglyVertical ? 8 : 6));
	if (!offset)
		return noErr;
	if (offset > size || size - offset < 8)
		return kATSInvalidFontTableAccess;
	ItemCount tracks = read16(bytes + offset);
	if (tracks > (size - offset - 8) / 8)
		return kATSInvalidFontTableAccess;
	*trackOffset = offset + 8;
	*count = tracks;
	return noErr;
}

OSStatus ATSUCountFontTracking(ATSUFontID iFontID, ATSUVerticalCharacterType iCharacterOrientation, ItemCount *oTrackingCount)
{
	if (!oTrackingCount)
		return paramErr;
	size_t offset;
	CFDataRef data = NULL;
	OSStatus status = copyTrack(iFontID, iCharacterOrientation, &data, &offset, oTrackingCount);
	if (data)
		CFRelease(data);
	return status;
}

OSStatus ATSUGetIndFontTracking(ATSUFontID iFontID, ATSUVerticalCharacterType iCharacterOrientation,
		ItemCount iTrackIndex, Fixed *oFontTrackingValue, FontNameCode *oNameCode)
{
	if (!oFontTrackingValue && !oNameCode)
		return paramErr;
	size_t offset;
	ItemCount count;
	CFDataRef data = NULL;
	OSStatus status = copyTrack(iFontID, iCharacterOrientation, &data, &offset, &count);
	if (status == noErr) {
		if (iTrackIndex < count) {
			const UInt8 *entry = CFDataGetBytePtr(data) + offset + iTrackIndex * 8;
			if (oFontTrackingValue)
				*oFontTrackingValue = (Fixed) read32(entry);
			if (oNameCode)
				*oNameCode = read16(entry + 4);
		} else {
			status = paramErr;
		}
	}
	if (data)
		CFRelease(data);
	return status;
}

OSStatus ATSUGetFontVariationNameCode(ATSUFontID iFontID, ATSUFontVariationAxis iAxis, FontNameCode *oNameCode)
{
	if (!oNameCode)
		return paramErr;
	CTFontDescriptorRef descriptor = ATSFontCopyDescriptorFromID(iFontID);
	if (!descriptor)
		return kATSUInvalidFontErr;
	CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, 12, NULL);
	CFRelease(descriptor);
	CFDataRef data = font ? CTFontCopyTable(font, 'fvar', kCTFontTableOptionNoOptions) : NULL;
	if (font) CFRelease(font);
	if (!data)
		return kATSUNotSetErr;
	size_t size = (size_t) CFDataGetLength(data);
	const UInt8 *bytes = CFDataGetBytePtr(data);
	OSStatus status = kATSUNotSetErr;
	if (size >= 16) {
		size_t offset = read16(bytes + 4), count = read16(bytes + 8), stride = read16(bytes + 10);
		if (stride >= 20 && offset <= size && count <= (size - offset) / stride)
			for (size_t i = 0; i < count; i++) {
				const UInt8 *axis = bytes + offset + i * stride;
				if (read32(axis) == iAxis) {
					*oNameCode = read16(axis + 18);
					status = noErr;
					break;
				}
			}
	}
	CFRelease(data);
	return status;
}
#endif

#ifndef __LP64__
#include <QD/ATSUnicodeObjects.h>
#include <string.h>

OSStatus ATSUCalculateBaselineDeltas(ATSUStyle iStyle, BslnBaselineClass iBaselineClass, BslnBaselineRecord oBaselineDeltas)
{
	if (!oBaselineDeltas || iBaselineClass >= kBSLNNumBaselineClasses)
		return paramErr;
	if (!ATSStyleIsValid(iStyle))
		return kATSUInvalidStyleErr;
	CTFontRef font = ATSMakeStyleFont(iStyle);
	if (!font)
		return kATSUInvalidFontErr;
	CFDataRef data = CTFontCopyTable(font, 'bsln', kCTFontTableOptionNoOptions);
	if (!data) {
		// A font with no baseline table contributes no baseline changes.
		memset(oBaselineDeltas, 0, sizeof(BslnBaselineRecord));
		CFRelease(font);
		return noErr;
	}
	OSStatus status = kATSInvalidFontTableAccess;
	if (CFDataGetLength(data) >= 8 + kBSLNNumBaselineClasses * 2) {
		const UInt8 *bytes = CFDataGetBytePtr(data);
		UInt16 format = read16(bytes + 4);
		double unitsPerEm = CTFontGetUnitsPerEm(font);
		if (format <= 1 && unitsPerEm > 0) {
			short origin = (short) read16(bytes + 8 + iBaselineClass * 2);
			double scale = CTFontGetSize(font) * 65536.0 / unitsPerEm;
			for (unsigned i = 0; i < kBSLNNumBaselineClasses; i++)
				oBaselineDeltas[i] = (Fixed) (((short) read16(bytes + 8 + i * 2) - origin) * scale);
			status = noErr;
		}
	}
	CFRelease(data);
	CFRelease(font);
	return status;
}
#endif
