// SPDX-License-Identifier: GPL-3.0-only
// The few Mac types StringCompare.cpp uses, for building it on a host without the Mac headers (check_relstring.cpp).
#ifndef RELSTRING_SHIM_H
#define RELSTRING_SHIM_H
#include <stdbool.h>
typedef unsigned char Boolean;
typedef const unsigned char* ConstStr255Param;
typedef short ScriptCode;
typedef short LangCode;
typedef char* Handle;
typedef char* Ptr;
enum { smSystemScript = -1 };
short RelString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive);
short relstring(const char* str1, const char* str2, Boolean caseSensitive, Boolean diacSensitive);
Boolean EqualString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive);
short TextOrder(const void* aPtr, const void* bPtr, short aLen, short bLen, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang);
#endif
