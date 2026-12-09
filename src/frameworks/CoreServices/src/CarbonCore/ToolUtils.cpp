/*
This file is part of Darling.

Copyright (C) 2012-2013 Lubos Dolezel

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

#include <CarbonCore/ToolUtils.h>
#include <stdint.h>


// The byte of the bit (bit 0 is the high-order bit of the first byte) and its mask within that byte.
static unsigned char* bitByte(void* bytePtr, long bitNum)
{
	return static_cast<unsigned char*>(bytePtr) + (bitNum >> 3);
}

static unsigned char bitMask(long bitNum)
{
	return (unsigned char)(0x80 >> (bitNum & 7));
}

Boolean BitTst(const void* bytePtr, long bitNum)
{
	return (*bitByte(const_cast<void*>(bytePtr), bitNum) & bitMask(bitNum)) != 0;
}

void BitSet(void* bytePtr, long bitNum)
{
	*bitByte(bytePtr, bitNum) |= bitMask(bitNum);
}

void BitClr(void* bytePtr, long bitNum)
{
	*bitByte(bytePtr, bitNum) &= (unsigned char)~bitMask(bitNum);
}

long BitAnd(long v1, long v2)
{
	return v1 & v2;
}

long BitOr(long v1, long v2)
{
	return v1 | v2;
}

long BitXor(long v1, long v2)
{
	return v1 ^ v2;
}

long BitNot(long v1)
{
	return ~v1;
}

// The direction is the sign of the count and the distance its magnitude modulo 32; zeroes come in on either side.
long BitShift(long value, short count)
{
	uint32_t bits = (uint32_t)value;
	int distance = (count < 0 ? -(int)count : (int)count) & 31;

	return (long)(int32_t)(count >= 0 ? bits << distance : bits >> distance);
}

#ifndef __LP64__

#ifdef __cplusplus
extern "C"
#endif
short HiWord(long value)
{
    unsigned long bits = (unsigned long)value;
    unsigned long word = (bits >> 16) & 0xffffUL;

    return (short)(word >= 0x8000UL
        ? (long)word - 65536L : (long)word);
}

#ifdef __cplusplus
extern "C"
#endif
short LoWord(long value)
{
    unsigned long word = (unsigned long)value & 0xffffUL;

    return (short)(word >= 0x8000UL
        ? (long)word - 65536L : (long)word);
}

#endif
