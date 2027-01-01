/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "CMLegacyPrivate.h"
#include <CarbonCore/MixedModeCallable.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct ComponentState {
	CMWorldRef world;
	void *instance;
};

static struct ComponentState *state(const UInt32 *storage)
{
	return storage ? (struct ComponentState *) (uintptr_t) *storage : NULL;
}

CMError CMMOpen(UInt32 *cmmStorage, void *cmmInstance)
{
	if (!cmmStorage)
		return paramErr;
	struct ComponentState *component = calloc(1, sizeof(*component));
	if (!component)
		return memFullErr;
	component->instance = cmmInstance;
	*cmmStorage = (UInt32) (uintptr_t) component;
	return noErr;
}

CMError CMMClose(UInt32 *cmmStorage)
{
	struct ComponentState *component = state(cmmStorage);
	if (!component)
		return paramErr;
	CWDisposeColorWorld(component->world);
	free(component);
	*cmmStorage = 0;
	return noErr;
}

static CMError replaceWorld(struct ComponentState *component, CMWorldRef world, CMError status)
{
	if (status == noErr) {
		CWDisposeColorWorld(component->world);
		component->world = world;
	}
	return status;
}

CMError NCMMInit(UInt32 *cmmStorage, CMProfileRef srcProfile, CMProfileRef dstProfile)
{
	struct ComponentState *component = state(cmmStorage);
	if (!component)
		return paramErr;
	CMWorldRef world = NULL;
	CMError status = NCWNewColorWorld(&world, srcProfile, dstProfile);
	return replaceWorld(component, world, status);
}

CMError CMMMatchColors(UInt32 *cmmStorage, CMColor *colors, UInt32 count)
{
	struct ComponentState *component = state(cmmStorage);
	return component ? CWMatchColors(component->world, colors, count) : paramErr;
}

CMError CMMCheckColors(UInt32 *cmmStorage, CMColor *colors, UInt32 count, UInt8 *result)
{
	struct ComponentState *component = state(cmmStorage);
	return component ? CWCheckColors(component->world, colors, count, result) : paramErr;
}

CMError CMMValidateProfile(UInt32 *cmmStorage, CMProfileRef prof, Boolean *valid)
{
	if (!state(cmmStorage) || !valid)
		return paramErr;
	*valid = false;
	if (!_CMIsProfile(prof))
		return cmInvalidProfile;
	CFDataRef data = ColorSyncProfileCopyData((ColorSyncProfileRef) prof, NULL);
	if (!data)
		return cmInvalidProfile;
	ColorSyncProfileRef parsed = ColorSyncProfileCreate(data, NULL);
	*valid = parsed != NULL;
	if (parsed)
		CFRelease(parsed);
	CFRelease(data);
	return noErr;
}

CMError CMMMatchBitmap(UInt32 *cmmStorage, CMBitmap *bitmap, CMBitmapCallBackUPP progressProc,
		void *refCon, CMBitmap *matchedBitmap)
{
	struct ComponentState *component = state(cmmStorage);
	return component ? CWMatchBitmap(component->world, bitmap, progressProc, refCon, matchedBitmap) : paramErr;
}

CMError CMMCheckBitmap(UInt32 *cmmStorage, const CMBitmap *bitmap, CMBitmapCallBackUPP progressProc,
		void *refCon, CMBitmap *resultBitmap)
{
	struct ComponentState *component = state(cmmStorage);
	return component ? CWCheckBitmap(component->world, bitmap, progressProc, refCon, resultBitmap) : paramErr;
}

CMError CMMMatchFloatBitmap(UInt32 *cmmStorage, const CMFloatBitmap *bitmap, CMFloatBitmap *resultBitmap)
{
	struct ComponentState *component = state(cmmStorage);
	return component ? _CMMatchFloatBitmap(component->world, bitmap, resultBitmap) : paramErr;
}

static NCMConcatProfileSet *convertSet(const CMConcatProfileSet *set)
{
	if (!set || set->count < 2)
		return NULL;
	NCMConcatProfileSet *converted = calloc(1, offsetof(NCMConcatProfileSet, profileSpecs) +
		set->count * sizeof(NCMConcatProfileSpec));
	if (!converted)
		return NULL;
	converted->cmm = kDefaultCMMSignature;
	converted->profileCount = set->count;
	for (UInt16 i = 0; i < set->count; i++) {
		converted->profileSpecs[i].profile = set->profileSet[i];
		converted->profileSpecs[i].renderingIntent = kUseProfileIntent;
		converted->profileSpecs[i].transformTag = i ? kUseBtoA : kUseAtoB;
	}
	return converted;
}

CMError CMMConcatInit(UInt32 *cmmStorage, CMConcatProfileSet *profileSet)
{
	if (!state(cmmStorage) || !profileSet || profileSet->count < 2)
		return paramErr;
	NCMConcatProfileSet *set = convertSet(profileSet);
	if (!set)
		return memFullErr;
	CMError status = NCMMConcatInit(cmmStorage, set, NULL, NULL);
	free(set);
	return status;
}

CMError NCMMConcatInit(UInt32 *cmmStorage, NCMConcatProfileSet *profileSet, CMConcatCallBackUPP proc, void *refCon)
{
	struct ComponentState *component = state(cmmStorage);
	if (!component)
		return paramErr;
	CMWorldRef world = NULL;
	CMError status = CWConcatColorWorld(&world, profileSet, proc, refCon);
	return replaceWorld(component, world, status);
}

CMError CMMSetProperties(UInt32 *cmmStorage, CMWorldRef cw, CFStringRef requestedKey)
{
	struct ComponentState *component = state(cmmStorage);
	if (!component || !cw || !requestedKey)
		return paramErr;
	CFTypeRef value = _CMCopyWorldProperty(cw, requestedKey);
	CMError status = _CMSetWorldProperty(component->world, requestedKey, value);
	if (value)
		CFRelease(value);
	return status;
}

static void write16(UInt8 *bytes, UInt16 value)
{
	bytes[0] = value >> 8;
	bytes[1] = value;
}

static void write32(UInt8 *bytes, UInt32 value)
{
	write16(bytes, value >> 16);
	write16(bytes + 2, value);
}

static unsigned colorChannels(OSType colorSpace)
{
	switch (colorSpace) {
		case cmRGBData: return 3;
		case cmGrayData: return 1;
		case cmCMYKData: return 4;
		default: return 0;
	}
}

static CFDataRef createLink(CMWorldRef world, OSType source, OSType target)
{
	enum { grid = 9, tagOffset = 144, tableOffset = tagOffset + 52 };
	unsigned in = colorChannels(source), out = colorChannels(target);
	if (!in || !out)
		return NULL;
	UInt32 points = 1;
	for (unsigned i = 0; i < in; i++)
		points *= grid;
	size_t length = tableOffset + 4 * (in + out) + 2 * points * out;
	length = (length + 3) & ~(size_t) 3;
	CFMutableDataRef data = CFDataCreateMutable(NULL, length);
	if (!data)
		return NULL;
	CFDataSetLength(data, length);
	UInt8 *bytes = CFDataGetMutableBytePtr(data);
	write32(bytes, length);
	write32(bytes + 8, 0x02100000);
	write32(bytes + 12, 'link');
	write32(bytes + 16, source);
	write32(bytes + 20, target);
	write32(bytes + 36, 'acsp');
	write32(bytes + 68, 0x0000f6d6);
	write32(bytes + 72, 0x00010000);
	write32(bytes + 76, 0x0000d32d);
	write32(bytes + 128, 1);
	write32(bytes + 132, 'A2B0');
	write32(bytes + 136, tagOffset);
	write32(bytes + 140, length - tagOffset);
	write32(bytes + tagOffset, 'mft2');
	bytes[tagOffset + 8] = in;
	bytes[tagOffset + 9] = out;
	bytes[tagOffset + 10] = grid;
	for (unsigned i = 0; i < 3; i++)
		write32(bytes + tagOffset + 12 + i * 16, 0x10000);
	write16(bytes + tagOffset + 48, 2);
	write16(bytes + tagOffset + 50, 2);
	UInt8 *cursor = bytes + tableOffset;
	for (unsigned i = 0; i < in; i++, cursor += 4)
		write16(cursor + 2, 65535);
	for (UInt32 i = 0; i < points; i++) {
		CGFloat input[4], output[4];
		UInt32 index = i;
		for (unsigned channel = in; channel > 0; channel--) {
			input[channel - 1] = (index % grid) / (double) (grid - 1);
			index /= grid;
		}
		if (_CMConvertComponents(world, input, output, NULL) != noErr) {
			CFRelease(data);
			return NULL;
		}
		for (unsigned j = 0; j < out; j++, cursor += 2)
			write16(cursor, (UInt16) round(fmax(0, fmin(1, output[j])) * 65535));
	}
	for (unsigned i = 0; i < out; i++, cursor += 4)
		write16(cursor + 2, 65535);
	return data;
}

CMError CMMNewLinkProfile(UInt32 *cmmStorage, CMProfileRef *prof, const CMProfileLocation *targetLocation,
		CMConcatProfileSet *profileSet)
{
	if (!state(cmmStorage) || !prof || !targetLocation || !profileSet || profileSet->count < 2)
		return paramErr;
	*prof = NULL;
	NCMConcatProfileSet *set = convertSet(profileSet);
	if (!set)
		return memFullErr;
	CMWorldRef world = NULL;
	CMError status = CWConcatColorWorld(&world, set, NULL, NULL);
	if (status == noErr) {
		CFDataRef data = createLink(world, _CMProfileSpace(set->profileSpecs[0].profile),
			_CMProfileSpace(set->profileSpecs[set->profileCount - 1].profile));
		if (data) {
			ColorSyncProfileRef profile = ColorSyncProfileCreate(data, NULL);
			status = profile ? _CMWriteProfileData(targetLocation, data) : cmInvalidProfile;
			if (status == noErr)
				*prof = (CMProfileRef) profile;
			else if (profile)
				CFRelease(profile);
			CFRelease(data);
		} else
			status = cmCantConcatenateError;
	}
	CWDisposeColorWorld(world);
	free(set);
	return status;
}

CMError NCMMNewLinkProfile(UInt32 *cmmStorage, CMProfileRef prof, NCMConcatProfileSet *profileSet,
		CMConcatCallBackUPP proc, void *refCon)
{
	if (!state(cmmStorage) || !profileSet || profileSet->profileCount < 2)
		return paramErr;
	if (!_CMIsProfile(prof))
		return cmInvalidProfile;
	CMWorldRef world = NULL;
	CMError status = CWConcatColorWorld(&world, profileSet, proc, refCon);
	if (status != noErr)
		return status;
	CFDataRef data = createLink(world, _CMProfileSpace(profileSet->profileSpecs[0].profile),
		_CMProfileSpace(profileSet->profileSpecs[profileSet->profileCount - 1].profile));
	if (data) {
		extern bool _ColorSyncProfileReplaceData(ColorSyncProfileRef profile, CFDataRef data);
		status = _ColorSyncProfileReplaceData((ColorSyncProfileRef) prof, data) ? noErr : cmInvalidProfile;
		CFRelease(data);
	} else
		status = cmCantConcatenateError;
	CWDisposeColorWorld(world);
	return status;
}

static CMError writeSpool(CMFlattenUPP proc, void *context, const char *text)
{
	if (!proc)
		return paramErr;
	CMFlattenProcPtr spool = _MixedModeCallableProc(proc);
	SInt32 size = strlen(text);
	CMError status = spool(cmOpenWriteSpool, &size, NULL, context);
	if (status != noErr)
		return status;
	size = strlen(text);
	status = spool(cmWriteSpool, &size, (void *) text, context);
	OSErr closed = spool(cmCloseSpool, &size, NULL, context);
	return status == noErr ? closed : status;
}

CMError CMMGetPS2ColorRenderingIntent(UInt32 *cmmStorage, CMProfileRef srcProf, UInt32 flags,
		CMFlattenUPP proc, void *refCon)
{
	if (!state(cmmStorage) || !proc)
		return paramErr;
	if (!_CMIsProfile(srcProf))
		return cmInvalidProfile;
	CFDataRef profile = ColorSyncProfileCopyData((ColorSyncProfileRef) srcProf, NULL);
	if (!profile || CFDataGetLength(profile) < 68) {
		if (profile)
			CFRelease(profile);
		return cmInvalidProfile;
	}
	const char *commands[] = {
		"/Perceptual setrenderingintent\n", "/RelativeColorimetric setrenderingintent\n",
		"/Saturation setrenderingintent\n", "/AbsoluteColorimetric setrenderingintent\n"
	};
	UInt32 intent = CFDataGetBytePtr(profile)[67];
	CFRelease(profile);
	return intent < 4 ? writeSpool(proc, refCon, commands[intent]) : cmInvalidProfile;
}

CMError CMMGetPS2ColorSpace(UInt32 *cmmStorage, CMProfileRef srcProf, UInt32 flags, CMFlattenUPP proc, void *refCon)
{
	if (!state(cmmStorage) || !proc)
		return paramErr;
	if (!_CMIsProfile(srcProf))
		return cmInvalidProfile;
	// The Quartz matcher does not generate a PostScript color space array.
	return cmMethodNotFound;
}

CMError CMMGetPS2ColorRendering(UInt32 *cmmStorage, CMProfileRef srcProf, CMProfileRef dstProf,
		UInt32 flags, CMFlattenUPP proc, void *refCon)
{
	if (!state(cmmStorage) || !proc)
		return paramErr;
	if (!_CMIsProfile(srcProf) || !_CMIsProfile(dstProf))
		return cmInvalidProfile;
	// The Quartz matcher does not generate PostScript rendering dictionaries.
	return cmMethodNotFound;
}

CMError CMMGetPS2ColorRenderingVMSize(UInt32 *cmmStorage, CMProfileRef srcProf, CMProfileRef dstProf, UInt32 *vmSize)
{
	if (!state(cmmStorage) || !vmSize)
		return paramErr;
	if (!_CMIsProfile(srcProf) || !_CMIsProfile(dstProf))
		return cmInvalidProfile;
	// There is no PostScript rendering dictionary to measure.
	return cmMethodNotFound;
}
#endif
