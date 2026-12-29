/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <CarbonCore/Collections.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static UInt32 readWord(const UInt8* bytes)
{
	return (UInt32) bytes[0] << 24 | (UInt32) bytes[1] << 16 | (UInt32) bytes[2] << 8 | bytes[3];
}

static bool validCollection(const UInt8* bytes, size_t size, UInt32 count, bool padded)
{
	while (count--)
	{
		if (size < 16)
			return false;
		UInt32 length = readWord(bytes + 12);
		if (length > INT32_MAX)
			return false;
		size_t step = 16 + (size_t) length + (padded ? length & 1 : 0);
		if (step > size)
			return false;
		size -= step;
		bytes += step;
	}
	return size == 0;
}

OSErr UnflattenCollectionFromHdl(Collection collection, Handle flattened)
{
	if (!collection || !flattened)
		return paramErr;
	Size size = GetHandleSize(flattened);
	if (size < 4 || !*flattened)
		return collectionVersionErr;
	UInt8* data = malloc(size);
	if (!data)
		return memFullErr;
	// Copy the complete stream before calling the Collection Manager.
	memcpy(data, *flattened, size);
	UInt32 count = readWord(data);
	const UInt8* bytes = data + 4;
	size_t length = size - 4;
	// GUESS: accept packed item payloads and the word padding used by word-aligned resource templates.
	bool padded = !validCollection(bytes, length, count, false);
	if (padded && !validCollection(bytes, length, count, true))
	{
		free(data);
		return collectionVersionErr;
	}
	Collection decoded = CloneCollection(collection);
	if (!decoded)
	{
		free(data);
		return memFullErr;
	}
	OSErr status = noErr;
	while (count-- && status == noErr)
	{
		CollectionTag tag = readWord(bytes);
		SInt32 id = readWord(bytes + 4), attributes = readWord(bytes + 8);
		UInt32 itemSize = readWord(bytes + 12);
		status = AddCollectionItem(decoded, tag, id, itemSize, bytes + 16);
		if (status == noErr)
			status = SetCollectionItemInfo(decoded, tag, id, kCollectionAllAttributes, attributes);
		bytes += 16 + itemSize + (padded ? itemSize & 1 : 0);
	}
	if (status == noErr && !CopyCollection(decoded, collection))
		status = memFullErr;
	DisposeCollection(decoded);
	free(data);
	return status;
}
