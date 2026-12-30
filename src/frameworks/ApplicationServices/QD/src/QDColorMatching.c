/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "QDPortPrivate.h"
#include <ColorSyncLegacy/CMApplication.h>
#include <CarbonCore/MixedModeCallable.h>
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct OpaqueCMMatchRef {
	CMWorldRef world;
	struct OpaqueCMMatchRef *previous;
};

struct PictureMatching {
	CMProfileRef destination;
	CMWorldRef world;
	CFMutableDataRef data;
	Boolean enabled;
	struct PictureMatching *previous;
};

static __thread CMMatchRef gMatching;
static __thread struct PictureMatching *gPictureMatching;

static Boolean validPixMap(const PixMap *pixMap)
{
	if (!pixMap || !pixMap->baseAddr || pixMap->bounds.right < pixMap->bounds.left ||
		pixMap->bounds.bottom < pixMap->bounds.top)
		return false;
	switch (pixMap->pixelSize) {
		case 1: case 2: case 4: case 8: case 16: case 32: break;
		default: return false;
	}
	return (pixMap->bounds.right - pixMap->bounds.left) * pixMap->pixelSize <= (pixMap->rowBytes & 0x3fff) * 8;
}

CMError CWMatchPixMap(CMWorldRef cw, PixMap *myPixMap, CMBitmapCallBackUPP progressProc, void *refCon)
{
	if (!cw)
		return paramErr;
	if (!validPixMap(myPixMap))
		return cmInvalidSrcMap;
	if (myPixMap->pixelSize <= 8) {
		if (!myPixMap->pmTable || !*myPixMap->pmTable)
			return cmInvalidSrcMap;
		CTabHandle table = myPixMap->pmTable;
		unsigned count = (*table)->ctSize + 1;
		if (count > (1u << myPixMap->pixelSize))
			return cmInvalidSrcMap;
		CMColor colors[256];
		for (unsigned i = 0; i < count; i++)
			memcpy(&colors[i].rgb, &(*table)->ctTable[i].rgb, sizeof(RGBColor));
		if (progressProc && _MixedModeCallableProc(progressProc)(0, refCon))
			return userCanceledErr;
		CMError status = CWMatchColors(cw, colors, count);
		if (status != noErr)
			return status;
		for (unsigned i = 0; i < count; i++)
			memcpy(&(*table)->ctTable[i].rgb, &colors[i].rgb, sizeof(RGBColor));
		(*table)->ctSeed = GetCTSeed();
		return noErr;
	}
	int width = myPixMap->bounds.right - myPixMap->bounds.left;
	int height = myPixMap->bounds.bottom - myPixMap->bounds.top;
	CMColor *row = width ? malloc((size_t) width * sizeof(*row)) : NULL;
	if (width && !row)
		return memFullErr;
	CMError status = noErr;
	for (int y = 0; y < height && status == noErr; y++) {
		if (progressProc && _MixedModeCallableProc(progressProc)(100L * y / height, refCon)) {
			status = userCanceledErr;
			break;
		}
		for (int x = 0; x < width; x++) {
			RGBColor color = QDReadPixMapColor(myPixMap, x, y);
			memcpy(&row[x].rgb, &color, sizeof(color));
		}
		status = CWMatchColors(cw, row, width);
		if (status == noErr)
			for (int x = 0; x < width; x++) {
				RGBColor color;
				memcpy(&color, &row[x].rgb, sizeof(color));
				QDWritePixMapColor(myPixMap, x, y, color);
			}
	}
	free(row);
	return status;
}

CMError CWCheckPixMap(CMWorldRef cw, PixMap *myPixMap, CMBitmapCallBackUPP progressProc,
		void *refCon, BitMap *resultBitMap)
{
	if (!cw)
		return paramErr;
	if (!validPixMap(myPixMap))
		return cmInvalidSrcMap;
	int width = myPixMap->bounds.right - myPixMap->bounds.left;
	int height = myPixMap->bounds.bottom - myPixMap->bounds.top;
	int size = (width + 7) / 8;
	if (!resultBitMap || !resultBitMap->baseAddr || resultBitMap->bounds.right - resultBitMap->bounds.left != width ||
		resultBitMap->bounds.bottom - resultBitMap->bounds.top != height || (resultBitMap->rowBytes & 0x3fff) < size)
		return cmInvalidDstMap;
	CMColor *row = width ? malloc((size_t) width * sizeof(*row)) : NULL;
	if (width && !row)
		return memFullErr;
	CMError status = noErr;
	for (int y = 0; y < height && status == noErr; y++) {
		if (progressProc && _MixedModeCallableProc(progressProc)(100L * y / height, refCon)) {
			status = userCanceledErr;
			break;
		}
		for (int x = 0; x < width; x++) {
			RGBColor color = QDReadPixMapColor(myPixMap, x, y);
			memcpy(&row[x].rgb, &color, sizeof(color));
		}
		UInt8 *destination = (UInt8 *) resultBitMap->baseAddr + y * (resultBitMap->rowBytes & 0x3fff);
		status = CWCheckColors(cw, row, width, destination);
	}
	free(row);
	return status;
}

CMError NCMBeginMatching(CMProfileRef src, CMProfileRef dst, CMMatchRef *myRef)
{
	if (!myRef)
		return paramErr;
	CMProfileRef source = NULL, target = NULL;
	CMError status = src ? noErr : CMGetDefaultProfileBySpace(cmRGBData, &source);
	if (status == noErr && !dst)
		status = CMGetSystemProfile(&target);
	CMWorldRef world = NULL;
	if (status == noErr)
		status = NCWNewColorWorld(&world, src ? src : source, dst ? dst : target);
	if (source)
		CMCloseProfile(source);
	if (target)
		CMCloseProfile(target);
	if (status != noErr)
		return status;
	CMMatchRef scope = malloc(sizeof(*scope));
	if (!scope) {
		CWDisposeColorWorld(world);
		return memFullErr;
	}
	scope->world = world;
	scope->previous = gMatching;
	gMatching = scope;
	*myRef = scope;
	return noErr;
}

void CMEndMatching(CMMatchRef myRef)
{
	CMMatchRef *link = &gMatching;
	while (*link && *link != myRef)
		link = &(*link)->previous;
	if (*link) {
		*link = myRef->previous;
		CWDisposeColorWorld(myRef->world);
		free(myRef);
	}
}

Boolean QDColorMatchingActive(void)
{
	return gPictureMatching ? gPictureMatching->enabled && gPictureMatching->world : gMatching != NULL;
}

RGBColor QDMatchRGBColor(RGBColor color)
{
	if (QDColorMatchingActive()) {
		CMColor value = { .rgb = {color.red, color.green, color.blue} };
		CMWorldRef world = gPictureMatching ? gPictureMatching->world : gMatching->world;
		if (CWMatchColors(world, &value, 1) == noErr)
			return (RGBColor) {value.rgb.red, value.rgb.green, value.rgb.blue};
	}
	return color;
}

void NCMDrawMatchedPicture(PicHandle myPicture, CMProfileRef dst, Rect *myRect)
{
	CMProfileRef target = dst;
	if (!target && CMGetSystemProfile(&target) != noErr)
		return;
	struct PictureMatching match = {target, NULL, NULL, true, gPictureMatching};
	CMProfileRef source = NULL;
	if (CMGetDefaultProfileBySpace(cmRGBData, &source) == noErr) {
		NCWNewColorWorld(&match.world, source, target);
		CMCloseProfile(source);
	}
	gPictureMatching = &match;
	DrawPicture(myPicture, myRect);
	gPictureMatching = match.previous;
	if (match.data)
		CFRelease(match.data);
	CWDisposeColorWorld(match.world);
	if (!dst)
		CMCloseProfile(target);
}

void CMEnableMatchingComment(Boolean enableIt)
{
	PicComment(enableIt ? cmEnableMatching : cmDisableMatching, 0, NULL);
}

// GUESS: put each profile fragment after its selector and finish with an empty end fragment.
static CMError writeComment(UInt16 selector, const UInt8 *bytes, size_t count)
{
	if (count > SHRT_MAX - 2)
		return cmRangeOverFlow;
	Handle record = NewHandle(count + 2);
	if (!record)
		return memFullErr;
	(*record)[0] = selector >> 8;
	(*record)[1] = selector;
	if (count)
		memcpy(*record + 2, bytes, count);
	PicComment(cmBeginProfile, count + 2, record);
	DisposeHandle(record);
	return noErr;
}

static OSErr profileCommentSpool(long command, long *size, void *data, void *refCon)
{
	switch (command) {
		case cmOpenWriteSpool:
			return writeComment(cmBeginProfileSel, NULL, 0);
		case cmCloseSpool:
			return writeComment(cmEndProfileSel, NULL, 0);
		case cmWriteSpool: {
			const UInt8 *bytes = data;
			for (long offset = 0; offset < *size;) {
				size_t piece = *size - offset;
				if (piece > SHRT_MAX - 2)
					piece = SHRT_MAX - 2;
				CMError status = writeComment(cmContinueProfileSel, bytes + offset, piece);
				if (status != noErr)
					return status;
				offset += piece;
			}
			return noErr;
		}
		default:
			return paramErr;
	}
}

CMError NCMUseProfileComment(CMProfileRef prof, UInt32 flags)
{
	if (flags == cmEmbedWholeProfile)
		return CMFlattenProfile(prof, 0, profileCommentSpool, NULL, NULL);
	if (flags != cmEmbedProfileIdentifier)
		return paramErr;
	UInt32 size = 0;
	CMError status = CMCreateProfileIdentifier(prof, NULL, &size);
	if (status != noErr)
		return status;
	CMProfileIdentifierPtr identifier = malloc(size);
	if (!identifier)
		return memFullErr;
	status = CMCreateProfileIdentifier(prof, identifier, &size);
	if (status == noErr) {
		// GUESS: the portable identifier comment uses the profile header fields in big-endian order.
		UInt8 *bytes = (UInt8 *) identifier;
		for (unsigned offset = 0; offset < offsetof(CMProfileIdentifier, ASCIIProfileDescription);) {
			Boolean date = (offset >= 24 && offset < 36) || (offset >= 128 && offset < 140);
			unsigned width = date ? 2 : 4;
			if (width == 2) {
				UInt16 value;
				memcpy(&value, bytes + offset, width);
				bytes[offset] = value >> 8;
				bytes[offset + 1] = value;
			} else {
				UInt32 value;
				memcpy(&value, bytes + offset, width);
				for (unsigned i = 0; i < width; i++)
					bytes[offset + i] = value >> (24 - 8 * i);
			}
			offset += width;
		}
		status = writeComment(cmProfileIdentifierSel, bytes, size);
	}
	free(identifier);
	return status;
}

static void useCommentProfile(struct PictureMatching *picture, CMProfileRef profile)
{
	CMWorldRef match = NULL;
	if (NCWNewColorWorld(&match, profile, picture->destination) == noErr) {
		CWDisposeColorWorld(picture->world);
		picture->world = match;
	}
}

void QDMatchPictureComment(short kind, unsigned size, const void *data)
{
	struct PictureMatching *picture = gPictureMatching;
	if (!picture)
		return;
	if (kind == cmEnableMatching || kind == cmDisableMatching) {
		picture->enabled = kind == cmEnableMatching;
		return;
	}
	if (kind == cmEndProfile) {
		CWDisposeColorWorld(picture->world);
		picture->world = NULL;
		return;
	}
	if (kind != cmBeginProfile || size < 2)
		return;
	const UInt8 *bytes = data;
	unsigned selector = (unsigned) bytes[0] << 8 | bytes[1];
	bytes += 2;
	size -= 2;
	if (selector == cmProfileIdentifierSel) {
		if (size < offsetof(CMProfileIdentifier, ASCIIProfileDescription) || size > sizeof(CMProfileIdentifier) + 256)
			return;
		UInt8 aligned[sizeof(CMProfileIdentifier) + 256] __attribute__((aligned(4)));
		CMProfileIdentifierPtr identifier = (CMProfileIdentifierPtr) aligned;
		memcpy(aligned, bytes, size);
		for (unsigned offset = 0; offset < offsetof(CMProfileIdentifier, ASCIIProfileDescription);) {
			Boolean date = (offset >= 24 && offset < 36) || (offset >= 128 && offset < 140);
			unsigned width = date ? 2 : 4;
			if (date) {
				UInt16 value = (UInt16) bytes[offset] << 8 | bytes[offset + 1];
				memcpy(aligned + offset, &value, 2);
			} else {
				UInt32 value = (UInt32) bytes[offset] << 24 | (UInt32) bytes[offset + 1] << 16 |
					(UInt32) bytes[offset + 2] << 8 | bytes[offset + 3];
				memcpy(aligned + offset, &value, 4);
			}
			offset += width;
		}
		if (identifier->ASCIIProfileDescriptionLen > size - offsetof(CMProfileIdentifier, ASCIIProfileDescription))
			return;
		UInt32 count;
		CMProfileSearchRef search;
		if (CMProfileIdentifierFolderSearch(identifier, &count, &search) == noErr) {
			CMProfileRef profile;
			if (count && CMSearchGetIndProfile(search, 1, &profile) == noErr) {
				useCommentProfile(picture, profile);
				CMCloseProfile(profile);
			}
			CMDisposeProfileSearch(search);
		}
		return;
	}
	if (selector == cmBeginProfileSel) {
		if (picture->data)
			CFRelease(picture->data);
		picture->data = CFDataCreateMutable(NULL, 0);
	}
	if (picture->data && selector <= cmEndProfileSel) {
		if (CFDataGetLength(picture->data) > 32 * 1024 * 1024 - size) {
			CFRelease(picture->data);
			picture->data = NULL;
			return;
		}
		CFDataAppendBytes(picture->data, bytes, size);
		if (selector == cmEndProfileSel) {
			CMProfileLocation location = { .locType = cmBufferBasedProfile };
			location.u.bufferLoc.buffer = (void *) CFDataGetBytePtr(picture->data);
			location.u.bufferLoc.size = CFDataGetLength(picture->data);
			CMProfileRef profile;
			if (CMOpenProfile(&profile, &location) == noErr) {
				useCommentProfile(picture, profile);
				CMCloseProfile(profile);
			}
			CFRelease(picture->data);
			picture->data = NULL;
		}
	}
}
#endif
