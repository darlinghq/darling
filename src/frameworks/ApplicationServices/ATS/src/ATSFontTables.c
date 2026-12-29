/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ATSInternal.h"
#include <stdlib.h>
#include <string.h>

#ifndef __LP64__
#include <CarbonCore/Resources.h>
#include <QD/Fonts.h>
#endif

static UInt16 read16(const UInt8 *bytes)
{
	return (UInt16) (bytes[0] << 8 | bytes[1]);
}

static UInt32 read32(const UInt8 *bytes)
{
	return (UInt32) read16(bytes) << 16 | read16(bytes + 2);
}

static void write16(UInt8 *bytes, UInt16 value)
{
	bytes[0] = (UInt8) (value >> 8);
	bytes[1] = (UInt8) value;
}

static void write32(UInt8 *bytes, UInt32 value)
{
	write16(bytes, (UInt16) (value >> 16));
	write16(bytes + 2, (UInt16) value);
}

// Whether the face whose table directory is at offset has this 'name' table (which tells the faces of a
// collection apart).
static Boolean faceHasNames(const UInt8 *bytes, size_t size, size_t offset, CFDataRef names)
{
	if (offset > size || size - offset < 12)
		return false;
	size_t count = read16(bytes + offset + 4);
	if (count > (size - offset - 12) / 16)
		return false;
	for (size_t i = 0; i < count; i++) {
		const UInt8 *record = bytes + offset + 12 + i * 16;
		if (read32(record) != 'name')
			continue;
		UInt32 start = read32(record + 8), length = read32(record + 12);
		return start <= size && length <= size - start && (CFIndex) length == CFDataGetLength(names) &&
			memcmp(bytes + start, CFDataGetBytePtr(names), length) == 0;
	}
	return false;
}

// The table directory as it is in the font's file.
static CFDataRef copyFileDirectory(CTFontDescriptorRef descriptor, CTFontRef font)
{
	CFURLRef url = CTFontDescriptorCopyAttribute(descriptor, kCTFontURLAttribute);
	if (!url)
		return NULL;
	CFDataRef data = NULL;
	CFURLCreateDataAndPropertiesFromResource(NULL, url, &data, NULL, NULL, NULL);
	CFRelease(url);
	if (!data)
		return NULL;

	const UInt8 *bytes = CFDataGetBytePtr(data);
	size_t size = (size_t) CFDataGetLength(data), offset = 0;
	CFDataRef directory = NULL;
	if (size >= 12 && read32(bytes) == 'ttcf') {
		CFDataRef names = CTFontCopyTable(font, 'name', kCTFontTableOptionNoOptions);
		UInt32 faces = read32(bytes + 8);
		offset = size;
		for (UInt32 i = 0; names && i < faces && i < (size - 12) / 4; i++) {
			UInt32 candidate = read32(bytes + 12 + (size_t) i * 4);
			if (faceHasNames(bytes, size, candidate, names)) {
				offset = candidate;
				break;
			}
		}
		if (names)
			CFRelease(names);
	}
	if (offset <= size && size - offset >= 12) {
		UInt32 tag = read32(bytes + offset);
		size_t length = 12 + (size_t) read16(bytes + offset + 4) * 16;
		if ((tag == 0x00010000 || tag == 'true' || tag == 'typ1' || tag == 'OTTO') && length <= size - offset)
			directory = CFDataCreate(NULL, bytes + offset, (CFIndex) length);
	}
	CFRelease(data);
	return directory;
}

// For a font without such a file (activated from memory, or a suitcase): a directory of the tables Core Text
// has, laid out one after the other.
static CFDataRef copyBuiltDirectory(CTFontRef font)
{
	CFArrayRef tags = CTFontCopyAvailableTables(font, kCTFontTableOptionNoOptions);
	if (!tags)
		return NULL;
	CFIndex count = CFArrayGetCount(tags);
	CFDataRef directory = NULL;
	UInt8 *bytes = count > 0 && count <= 0x0FFF ? calloc(1, 12 + (size_t) count * 16) : NULL;
	if (bytes) {
		UInt32 offset = 12 + (UInt32) count * 16;
		UInt16 selector = 0;
		while ((2 << selector) <= count)
			selector++;
		Boolean cff = false;
		for (CFIndex i = 0; i < count; i++) {
			UInt32 tag = (UInt32) (uintptr_t) CFArrayGetValueAtIndex(tags, i), sum = 0, length = 0;
			CFDataRef table = CTFontCopyTable(font, tag, kCTFontTableOptionNoOptions);
			if (tag == 'CFF ' || tag == 'CFF2')
				cff = true;
			if (table) {
				const UInt8 *data = CFDataGetBytePtr(table);
				length = (UInt32) CFDataGetLength(table);
				for (UInt32 j = 0; j < length; j++)
					sum += (UInt32) data[j] << (24 - 8 * (j & 3));
				CFRelease(table);
			}
			UInt8 *record = bytes + 12 + i * 16;
			write32(record, tag);
			write32(record + 4, sum);
			write32(record + 8, offset);
			write32(record + 12, length);
			offset += (length + 3) & ~3u;
		}
		write32(bytes, cff ? 'OTTO' : 0x00010000);
		write16(bytes + 4, (UInt16) count);
		write16(bytes + 6, (UInt16) (16 << selector));
		write16(bytes + 8, selector);
		write16(bytes + 10, (UInt16) (count * 16 - (16 << selector)));
		directory = CFDataCreate(NULL, bytes, 12 + count * 16);
		free(bytes);
	}
	CFRelease(tags);
	return directory;
}

static OSStatus copyDirectory(ATSFontRef id, CFDataRef *directory)
{
	CTFontDescriptorRef descriptor = ATSFontCopyDescriptorFromID(id);
	if (!descriptor)
		return kATSInvalidFontAccess;
	CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, 12, NULL);
	*directory = NULL;
	if (font) {
		*directory = copyFileDirectory(descriptor, font);
		if (!*directory)
			*directory = copyBuiltDirectory(font);
		CFRelease(font);
	}
	CFRelease(descriptor);
	return *directory ? noErr : kATSInvalidFontTableAccess;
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
