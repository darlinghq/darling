/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 The AppleScript scripting component: its subtype and the calls only it
 implements.
 Sources: Apple's Open Scripting Architecture Reference (2007,
 https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/)
 and Inside Macintosh: Interapplication Communication, chapter 10 (1993,
 https://developer.apple.com/library/archive/documentation/mac/IAC/IAC-422.html).
*/

#ifndef __OPENSCRIPTING_APPLESCRIPT_H__
#define __OPENSCRIPTING_APPLESCRIPT_H__

#include <OpenScripting/OSA.h>
#include <OpenScripting/ASRegistry.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	typeAppleScript = 'ascr',
};
enum {
	kAppleScriptSubtype = typeAppleScript,
	typeASStorage = typeAppleScript,
};

// Component Manager selectors of the AppleScript calls
enum {
	kASSelectInit                = 0x1001,
	kASSelectSetSourceStyles     = 0x1002,
	kASSelectGetSourceStyles     = 0x1003,
	kASSelectGetSourceStyleNames = 0x1004,
};

// OSAGetScriptInfo: whether the script has an open handler
enum {
	kASHasOpenHandler = 'hsod',
};

// ASInit defaults (since Mac OS X 10.5 the heap sizes are not used)
enum {
	kASDefaultMinStackSize       = 4 * 1024,
	kASDefaultPreferredStackSize = 16 * 1024,
	kASDefaultMaxStackSize       = 16 * 1024,
	kASDefaultMinHeapSize        = 4 * 1024,
	kASDefaultPreferredHeapSize  = 16 * 1024,
	kASDefaultMaxHeapSize        = 32L * 1024 * 1024,
};

// source styles
enum {
	kASSourceStyleUncompiledText     = 0,
	kASSourceStyleNormalText         = 1,
	kASSourceStyleLanguageKeyword    = 2,
	kASSourceStyleApplicationKeyword = 3,
	kASSourceStyleComment            = 4,
	kASSourceStyleLiteral            = 5,
	kASSourceStyleUserSymbol         = 6,
	kASSourceStyleObjectSpecifier    = 7,
	kASNumberOfSourceStyles          = 8,
};

OSAError ASInit(ComponentInstance scriptingComponent, SInt32 modeFlags, UInt32 minStackSize, UInt32 preferredStackSize,
	UInt32 maxStackSize, UInt32 minHeapSize, UInt32 preferredHeapSize, UInt32 maxHeapSize);
OSAError ASGetSourceStyleNames(ComponentInstance scriptingComponent, SInt32 modeFlags, AEDescList* resultingSourceStyleNamesList);
#if !__LP64__
// The style tables are TextEdit's (STHandle, TextEdit.h in HIToolbox).
struct STElement;
OSAError ASGetSourceStyles(ComponentInstance scriptingComponent, struct STElement*** resultingSourceStyles);
OSAError ASSetSourceStyles(ComponentInstance scriptingComponent, struct STElement** sourceStyles);
#endif
OSAError ASCopySourceAttributes(ComponentInstance scriptingComponent, CFArrayRef* resultingSourceAttributes);
OSAError ASSetSourceAttributes(ComponentInstance scriptingComponent, CFArrayRef sourceAttributes);

#ifdef __cplusplus
}
#endif

#endif
