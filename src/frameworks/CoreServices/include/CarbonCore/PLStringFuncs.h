/* Copyright (C) 2026 Lubos Dolezel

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

#ifndef _CC_PLSTRINGFUNCS_H
#define _CC_PLSTRINGFUNCS_H

#include <CarbonCore/TextUtils.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
short PLstrncmp(ConstStr255Param str1, ConstStr255Param str2, short num);
StringPtr PLstrncpy(StringPtr dest, ConstStr255Param source, short num);
StringPtr PLstrncat(StringPtr str1, ConstStr255Param append, short num);
Ptr PLstrrchr(ConstStr255Param str1, short ch1);
Ptr PLstrpbrk(ConstStr255Param str1, ConstStr255Param charSet);
short PLstrspn(ConstStr255Param str1, ConstStr255Param charSet);
Ptr PLstrstr(ConstStr255Param str1, ConstStr255Param searchStr);
short PLpos(ConstStr255Param str1, ConstStr255Param searchStr);
#endif

#ifdef __cplusplus
}
#endif

#endif
