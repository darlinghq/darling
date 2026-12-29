/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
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
	if (component <= 0)
		return 0;
	if (component >= 2 * 65535)
		return 65535;
	// GUESS: use nearest for the extra fractional bit to bound the quantization error.
	return (UInt16) ((component + 1) / 2);
}

CMError CMConvertFixedXYZToXYZ(const CMFixedXYZColor* src, CMXYZColor* dst, UInt32 count)
{
	if (count && (!src || !dst))
		return paramErr;
	for (UInt32 i = 0; i < count; i++)
		dst[i] = (CMXYZColor) { unsignedXYZ(src[i].X), unsignedXYZ(src[i].Y), unsignedXYZ(src[i].Z) };
	return noErr;
}
#endif
