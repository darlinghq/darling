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

// Helpers of the Mac Roman text calls (TextUtils.cpp, StringCompare.cpp)
#ifndef _CS_TEXTUTILS_INTERNAL_H
#define _CS_TEXTUTILS_INTERNAL_H

// The byte with its diacritical mark removed, and the byte in upper case (Mac Roman); a byte that has
// no such form is returned as it is.
unsigned char macRomanStripDiacritic(unsigned char c);
unsigned char macRomanUpper(unsigned char c);
unsigned char macRomanLower(unsigned char c);

// The character mapping of the Macintosh file system (Inside Macintosh: Text, Table 5-2), which RelString and UpperString use: a
// byte up to $D8 with its diacritical mark removed (stripMarks) and in upper case (toUpper); the bytes above $D8 are unchanged.
unsigned char macRomanFileSystemFold(unsigned char c, bool stripMarks, bool toUpper);

#endif
