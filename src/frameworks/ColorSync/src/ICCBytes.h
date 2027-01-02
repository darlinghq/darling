/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#ifndef _ICC_BYTES_H_
#define _ICC_BYTES_H_

#include <stdint.h>

#define ICC_SIG(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))
#define ICC_RGB ICC_SIG('R','G','B',' ')
#define ICC_GRAY ICC_SIG('G','R','A','Y')
#define ICC_CMYK ICC_SIG('C','M','Y','K')
#define ICC_LAB ICC_SIG('L','a','b',' ')
#define ICC_XYZ ICC_SIG('X','Y','Z',' ')
#define ICC_LINK ICC_SIG('l','i','n','k')
#define ICC_ABSTRACT ICC_SIG('a','b','s','t')
#define ICC_MLUC ICC_SIG('m','l','u','c')

static inline uint16_t ICCRead16(const uint8_t* p)
{
	return (uint16_t)((uint16_t)p[0] << 8 | p[1]);
}

static inline uint32_t ICCRead32(const uint8_t* p)
{
	return ICC_SIG(p[0], p[1], p[2], p[3]);
}

static inline double ICCReadFixed(const uint8_t* p)
{
	const uint32_t bits = ICCRead32(p);
	return (bits < 0x80000000u ? (double)bits : (double)bits - 4294967296.0) / 65536.0;
}

static inline void ICCWrite16(uint8_t* p, uint16_t value)
{
	p[0] = value >> 8;
	p[1] = value;
}

static inline void ICCWrite32(uint8_t* p, uint32_t value)
{
	ICCWrite16(p, value >> 16);
	ICCWrite16(p + 2, value);
}

#endif
