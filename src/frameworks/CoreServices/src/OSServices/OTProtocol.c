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

#include "OTInternal.h"

#if !__LP64__

#include <limits.h>
#include <string.h>

OTByteCount OTBufferDataSize(OTBuffer* buffer)
{
	OTByteCount total = 0;
	for (; buffer; buffer = buffer->fNext) {
		if (buffer->fLen > UINT_MAX - total)
			return UINT_MAX;
		total += buffer->fLen;
	}
	return total;
}

Boolean OTReadBuffer(OTBufferInfo* buffer, void* dest, OTByteCount* len)
{
	if (!buffer || !len || (!dest && *len))
		return false;
	OTByteCount requested = *len;
	*len = 0;
	while (buffer->fBuffer) {
		OTBuffer* current = buffer->fBuffer;
		if (buffer->fOffset >= current->fLen) {
			buffer->fBuffer = current->fNext;
			buffer->fOffset = 0;
			continue;
		}
		if (*len == requested)
			break;
		if (!current->fData)
			return false;
		OTByteCount count = current->fLen - buffer->fOffset;
		if (count > requested - *len)
			count = requested - *len;
		memcpy((UInt8*) dest + *len, current->fData + buffer->fOffset, count);
		buffer->fOffset += count;
		*len += count;
	}
	// GUESS: Return whether the full requested amount was read. The count also describes a short read.
	return *len == requested;
}

void OTReleaseBuffer(OTBuffer* buffer)
{
	// No provider in Darling hands out STREAMS message buffers.
}

Boolean OTClearBit(UInt8* bitMap, OTByteCount bitNo)
{
	return bitMap && OTAtomicClearBit(&bitMap[bitNo / 8], bitNo % 8);
}

Boolean OTSetBit(UInt8* bitMap, OTByteCount bitNo)
{
	return bitMap && OTAtomicSetBit(&bitMap[bitNo / 8], bitNo % 8);
}

Boolean OTTestBit(UInt8* bitMap, OTByteCount bitNo)
{
	return bitMap && OTAtomicTestBit(&bitMap[bitNo / 8], bitNo % 8);
}

OTResult OTSetFirstClearBit(UInt8* bitMap, OTByteCount startBit, OTByteCount numBits)
{
	if (!bitMap)
		return -1;
	// GUESS: numBits bounds the whole bitmap, and no free bit is reported as -1.
	for (OTByteCount bit = startBit; bit < numBits && bit <= INT32_MAX; ++bit) {
		if (!OTSetBit(bitMap, bit))
			return (OTResult) bit;
	}
	return -1;
}

#endif
