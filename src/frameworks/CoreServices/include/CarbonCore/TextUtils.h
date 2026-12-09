#ifndef TEXTUTILS_H
#define TEXTUTILS_H
#include "MacTypes.h"
#include <CarbonCore/TextCommon.h>

#ifdef __cplusplus
extern "C" {
#endif

// There are many functions missing, but will be added as-needed.
// There is no point in spending time implementing all this ancient stuff.

StringHandle NewString(const Str255 str);
void SetString(StringHandle handle, const Str255 str);

void UpperString(Str255 str, Boolean diac);
void upperstring(char* str, Boolean diac);

#if !__LP64__
StringHandle GetString(short stringID);
void GetIndString(Str255 theString, short strListID, short itemIndex);
void StripDiacritics(Ptr textPtr, short len, ScriptCode script);
void UppercaseStripDiacritics(Ptr textPtr, short len, ScriptCode script);
// Mac Roman text is the text of smRoman and smSystemScript; other scripts convert only the ASCII letters
void UppercaseText(char* textPtr, short len, ScriptCode script);
void LowercaseText(char* textPtr, short len, ScriptCode script);
// 0 if the texts are the same without regard to case and diacritical marks, else 1; itl2Handle is not used
short IdenticalText(const void* aPtr, const void* bPtr, short aLen, short bLen, Handle itl2Handle);
#endif

// Pascal strings. The result of PLstrcpy and PLstrcat is the destination.
StringPtr PLstrcpy(StringPtr str1, ConstStr255Param str2);
StringPtr PLstrcat(StringPtr str1, ConstStr255Param str2);
// The difference of the first bytes that differ, else -1 or 1 by length, 0 for equal strings
short PLstrcmp(ConstStr255Param str1, ConstStr255Param str2);
short PLstrlen(ConstStr255Param str);
long Munger(Handle h, long offset, const void* ptr1, long len1, const void* ptr2, long len2);

void c2pstrcpy(Str255 dst, const char* src);
void p2cstrcpy(char* dst, const Str255 src);
void CopyPascalStringToC(const Str255 src, char* dst);
void CopyCStringToPascal(const char* src, Str255 dst);
StringPtr c2pstr(char* str);
StringPtr C2PStr(Ptr str);
char* p2cstr(StringPtr str);
Ptr P2CStr(StringPtr str);

void OSTypeToCString(OSType theType, char* theString);

#ifdef __cplusplus
}
#endif

#endif
