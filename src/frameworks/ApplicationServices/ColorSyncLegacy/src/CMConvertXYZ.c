/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <CarbonCore/MacErrors.h>
#include <ColorSyncLegacy/CMApplication.h>

CMError CMConvertXYZToFixedXYZ(const CMXYZColor* src, CMFixedXYZColor* dst, UInt32 count)
{
	if (count && (!src || !dst))
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		// Unsigned 1.15 to signed 16.16. All input values fit exactly.
		dst[i] = (CMFixedXYZColor) { (Fixed) src[i].X * 2, (Fixed) src[i].Y * 2, (Fixed) src[i].Z * 2 };
	}
	return noErr;
}

static UInt16 unsignedXYZ(Fixed component)
{
	if (component < 0 || component > 2 * 65535)
		return 65535; // out of range, negative values too, as measured on Mac OS X 10.14.4
	// GUESS: use nearest for the extra fractional bit to bound the quantization error.
	return (UInt16) ((component + 1) / 2);
}

CMError CMConvertFixedXYZToXYZ(const CMFixedXYZColor* src, CMXYZColor* dst, UInt32 count)
{
	if (count && (!src || !dst))
		return paramErr;
	CMError status = noErr;
	for (UInt32 i = 0; i < count; i++) {
		CMFixedXYZColor in = src[i];
		if (in.X < 0 || in.X > 2 * 65535 || in.Y < 0 || in.Y > 2 * 65535 || in.Z < 0 || in.Z > 2 * 65535)
			status = cmRangeOverFlow;
		dst[i] = (CMXYZColor) { unsignedXYZ(in.X), unsignedXYZ(in.Y), unsignedXYZ(in.Z) };
	}
	return status;
}
#endif
