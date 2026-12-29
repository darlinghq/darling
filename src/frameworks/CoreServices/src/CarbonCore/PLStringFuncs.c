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

#include <CarbonCore/PLStringFuncs.h>
#include <string.h>

#if !__LP64__
static short boundedLength(ConstStr255Param string, short limit)
{
	if (limit <= 0)
		return 0;
	return string[0] < limit ? string[0] : limit;
}

short PLstrncmp(ConstStr255Param str1, ConstStr255Param str2, short num)
{
	short length1 = boundedLength(str1, num);
	short length2 = boundedLength(str2, num);
	short count = length1 < length2 ? length1 : length2;
	for (short i = 1; i <= count; ++i)
	{
		if (str1[i] != str2[i])
			return str1[i] - str2[i];
	}
	return (length1 > length2) - (length1 < length2);
}

StringPtr PLstrncpy(StringPtr dest, ConstStr255Param source, short num)
{
	short count = boundedLength(source, num);
	memmove(dest + 1, source + 1, count);
	dest[0] = (unsigned char) count;
	return dest;
}

StringPtr PLstrncat(StringPtr str1, ConstStr255Param append, short num)
{
	short count = boundedLength(append, num);
	short room = 255 - str1[0];
	if (count > room)
		count = room;
	memmove(str1 + 1 + str1[0], append + 1, count);
	str1[0] += count;
	return str1;
}

Ptr PLstrrchr(ConstStr255Param str1, short ch1)
{
	for (short i = str1[0]; i > 0; --i)
	{
		if (str1[i] == (unsigned char) ch1)
			return (Ptr) (str1 + i);
	}
	return NULL;
}

Ptr PLstrpbrk(ConstStr255Param str1, ConstStr255Param charSet)
{
	for (short i = 1; i <= str1[0]; ++i)
	{
		if (memchr(charSet + 1, str1[i], charSet[0]))
			return (Ptr) (str1 + i);
	}
	return NULL;
}

short PLstrspn(ConstStr255Param str1, ConstStr255Param charSet)
{
	short count = 0;
	while (count < str1[0] && memchr(charSet + 1, str1[count + 1], charSet[0]))
		++count;
	return count;
}

Ptr PLstrstr(ConstStr255Param str1, ConstStr255Param searchStr)
{
	short end = str1[0] - searchStr[0];
	for (short i = 0; i <= end; ++i)
	{
		if (memcmp(str1 + 1 + i, searchStr + 1, searchStr[0]) == 0)
			return (Ptr) (str1 + 1 + i);
	}
	return NULL;
}

short PLpos(ConstStr255Param str1, ConstStr255Param searchStr)
{
	Ptr match = PLstrstr(str1, searchStr);
	return match ? (short) ((ConstStringPtr) match - str1) : 0;
}
#endif
