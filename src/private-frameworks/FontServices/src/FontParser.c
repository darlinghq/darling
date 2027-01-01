/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <CoreGraphics/CoreGraphics.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>

/* What the font says about embedding it: the fsType field of its OS/2 table in the upper 16 bits. The argument is what
   CGFontGetParserFont returns, which in Darling is the CGFont itself. Font Book is the known caller.
   Probed on macOS 26.7.3: fsType 0, 2, 4, 8, 0x100 and 0x200 give fsType << 16; the lower 16 bits were 0 for every font
   tried, so what sets them is not known. */
uint32_t FPFontGetProtectionInfo(void* parserFont)
{
	enum { fsTypeOffset = 8 };
	CFDataRef os2 = CGFontCopyTableForTag((CGFontRef) parserFont, 'OS/2');
	uint32_t info = 0;
	if (os2 && CFDataGetLength(os2) >= fsTypeOffset + 2)
	{
		const UInt8* fsType = CFDataGetBytePtr(os2) + fsTypeOffset;
		info = (uint32_t) (fsType[0] << 8 | fsType[1]) << 16;
	}
	if (os2)
		CFRelease(os2);
	return info;
}
