/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _CM_LEGACY_PRIVATE_H_
#define _CM_LEGACY_PRIVATE_H_

#ifndef __LP64__

#include <ColorSyncLegacy/CMApplication.h>
#include <ColorSyncLegacy/CMMComponent.h>
#include <ColorSync/ColorSync.h>
#include <CoreGraphics/CoreGraphics.h>

Boolean _CMIsProfile(const void *profile);
CGColorSpaceRef _CMCreateColorSpace(CMProfileRef profile);
OSType _CMProfileSpace(CMProfileRef profile);
CMError _CMWriteProfileData(const CMProfileLocation *location, CFDataRef data);
CMError _CMMatchFloatBitmap(CMWorldRef world, const CMFloatBitmap *source, CMFloatBitmap *destination);
CMError _CMConvertComponents(CMWorldRef world, const CGFloat *input, CGFloat *output, Boolean *inGamut);
CMError _CMSetWorldProperty(CMWorldRef world, CFStringRef key, CFTypeRef value);
CFTypeRef _CMCopyWorldProperty(CMWorldRef world, CFStringRef key);

#endif
#endif
