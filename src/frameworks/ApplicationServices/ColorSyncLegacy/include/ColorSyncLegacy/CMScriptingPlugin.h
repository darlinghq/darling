/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ColorSyncLegacy_CMScriptingPlugin_H_
#define _ColorSyncLegacy_CMScriptingPlugin_H_

#include <ColorSyncLegacy/CMApplication.h>
#include <stddef.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif


CMError CMValidImage(const FSSpec *spec);
CMError CMGetImageSpace(const FSSpec *spec, OSType *space);
CMError CMEmbedImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, CMProfileRef embProf);
CMError CMUnembedImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl);
CMError CMMatchImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 qual, CMProfileRef srcProf, UInt32 srcIntent, CMProfileRef dstProf);
CMError CMProofImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 qual, CMProfileRef srcProf, UInt32 srcIntent, CMProfileRef dstProf, CMProfileRef prfProf);
CMError CMLinkImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 qual, CMProfileRef lnkProf, UInt32 lnkIntent);
CMError CMCountImageProfiles(const FSSpec *spec, UInt32 *count);
CMError CMGetIndImageProfile(const FSSpec *spec, UInt32 index, CMProfileRef *prof);
CMError CMSetIndImageProfile(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 index, CMProfileRef prof);

#ifdef __cplusplus
}
#endif
#endif
#endif
