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

#ifndef _CS_STRINGCOMPARE_H
#define _CS_STRINGCOMPARE_H
#include <CoreServices/MacTypes.h>
#include <CarbonCore/TextCommon.h>

#ifdef __cplusplus
extern "C" {
#endif

// ScriptOrder is in the 64-bit CarbonCore as well, although the header of Apple hides it there
short ScriptOrder(ScriptCode script1, ScriptCode script2);
#if !__LP64__ || defined(CARBONCORE_IMPLEMENTATION)
short LanguageOrder(LangCode language1, LangCode language2);
short TextOrder(const void* aPtr, const void* bPtr, short aLen, short bLen, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang);
Boolean EqualString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive);
// The order of two texts (CompareText) or Pascal strings (CompareString) of the system script: -1, 0 or 1, with the
// levels of TextOrder. itl2Handle is not used.
short CompareText(const void* aPtr, const void* bPtr, short aLen, short bLen, Handle itl2Handle);
short CompareString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle);
#if !__LP64__
short MacCompareString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle);
short MacReplaceText(Handle baseText, Handle substitutionText, Str15 key);
#endif

// The order of two Pascal strings of the given scripts and languages, as TextOrder
short StringOrder(ConstStr255Param aStr, ConstStr255Param bStr, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang);
// 0 if CompareString finds the strings equal, 1 if not
short IdenticalString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle);
#endif

// RelString and relstring are in the 64-bit CarbonCore as well, although the header of Apple hides them there:
// -1, 0 or 1 for the first string before, equal to, or after the second, with case and diacritical marks counting
// only if asked for
short RelString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive);
short relstring(const char* str1, const char* str2, Boolean caseSensitive, Boolean diacSensitive);

#ifdef __cplusplus
}
#endif

#endif
