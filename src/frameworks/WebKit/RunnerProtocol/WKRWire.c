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

#include "WKRWire.h"
#include <stdlib.h>
#include <string.h>

#define WKR_NULL_LENGTH 0xFFFFFFFFu

void WKRWriterInit(WKRWriter* w)
{
	w->bytes = NULL;
	w->length = 0;
	w->capacity = 0;
	w->failed = 0;
}

void WKRWriterFree(WKRWriter* w)
{
	free(w->bytes);
	WKRWriterInit(w);
}

static uint8_t* reserve(WKRWriter* w, uint32_t count)
{
	uint32_t needed;
	if (w->failed)
		return NULL;
	if (count > WKR_BODY_MAX || w->length > WKR_BODY_MAX - count) {
		w->failed = 1;
		return NULL;
	}
	needed = w->length + count;
	if (needed > w->capacity) {
		uint32_t capacity = w->capacity ? w->capacity : 256;
		uint8_t* bytes;
		while (capacity < needed)
			capacity = (capacity > WKR_BODY_MAX / 2) ? WKR_BODY_MAX : capacity * 2;
		bytes = (uint8_t*) realloc(w->bytes, capacity);
		if (bytes == NULL) {
			w->failed = 1;
			return NULL;
		}
		w->bytes = bytes;
		w->capacity = capacity;
	}
	w->length = needed;
	return w->bytes + needed - count;
}

void WKRWriteU32(WKRWriter* w, uint32_t v)
{
	uint8_t* p = reserve(w, 4);
	if (p == NULL)
		return;
	p[0] = (uint8_t) v;
	p[1] = (uint8_t) (v >> 8);
	p[2] = (uint8_t) (v >> 16);
	p[3] = (uint8_t) (v >> 24);
}

void WKRWriteI32(WKRWriter* w, int32_t v)
{
	WKRWriteU32(w, (uint32_t) v);
}

void WKRWriteU64(WKRWriter* w, uint64_t v)
{
	WKRWriteU32(w, (uint32_t) v);
	WKRWriteU32(w, (uint32_t) (v >> 32));
}

void WKRWriteI64(WKRWriter* w, int64_t v)
{
	WKRWriteU64(w, (uint64_t) v);
}

void WKRWriteF64(WKRWriter* w, double v)
{
	// The bit pattern of a double is in the processor's byte order like that of a u64 of the same
	// processor (true of every slice Darling builds), so it is carried as one.
	uint64_t bits;
	memcpy(&bits, &v, sizeof(bits));
	WKRWriteU64(w, bits);
}

void WKRWriteBytes(WKRWriter* w, const void* bytes, uint32_t length)
{
	uint32_t padded;
	uint8_t* p;
	if (bytes == NULL) {
		WKRWriteNullBytes(w);
		return;
	}
	if (length == WKR_NULL_LENGTH) {
		w->failed = 1;
		return;
	}
	WKRWriteU32(w, length);
	padded = (length + 3u) & ~3u;
	if (padded < length) {
		w->failed = 1;
		return;
	}
	p = reserve(w, padded);
	if (p == NULL)
		return;
	memcpy(p, bytes, length);
	memset(p + length, 0, padded - length);
}

void WKRWriteNullBytes(WKRWriter* w)
{
	WKRWriteU32(w, WKR_NULL_LENGTH);
}

void WKRWriteCString(WKRWriter* w, const char* utf8)
{
	if (utf8 == NULL) {
		WKRWriteNullBytes(w);
		return;
	}
	WKRWriteBytes(w, utf8, (uint32_t) strlen(utf8));
}

void WKRWriteRect(WKRWriter* w, double x, double y, double width, double height)
{
	WKRWriteF64(w, x);
	WKRWriteF64(w, y);
	WKRWriteF64(w, width);
	WKRWriteF64(w, height);
}

void WKRWriteHeader(WKRWriter* w, uint32_t serial, uint32_t replyTo, uint32_t viewID, uint32_t flags)
{
	WKRWriteU32(w, WKR_MAGIC);
	WKRWriteU32(w, WKR_PROTOCOL_VERSION);
	WKRWriteU32(w, serial);
	WKRWriteU32(w, replyTo);
	WKRWriteU32(w, viewID);
	WKRWriteU32(w, flags);
}

void WKRReaderInit(WKRReader* r, const void* bytes, uint32_t length)
{
	r->bytes = (const uint8_t*) bytes;
	r->length = length;
	r->offset = 0;
	r->failed = (bytes == NULL && length != 0);
}

static const uint8_t* take(WKRReader* r, uint32_t count)
{
	const uint8_t* p;
	if (r->failed || count > r->length - r->offset) {
		r->failed = 1;
		return NULL;
	}
	p = r->bytes + r->offset;
	r->offset += count;
	return p;
}

uint32_t WKRReadU32(WKRReader* r)
{
	const uint8_t* p = take(r, 4);
	if (p == NULL)
		return 0;
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

int32_t WKRReadI32(WKRReader* r)
{
	return (int32_t) WKRReadU32(r);
}

uint64_t WKRReadU64(WKRReader* r)
{
	uint64_t low = WKRReadU32(r);
	uint64_t high = WKRReadU32(r);
	return low | (high << 32);
}

int64_t WKRReadI64(WKRReader* r)
{
	return (int64_t) WKRReadU64(r);
}

double WKRReadF64(WKRReader* r)
{
	uint64_t bits = WKRReadU64(r);
	double v;
	memcpy(&v, &bits, sizeof(v));
	return v;
}

const uint8_t* WKRReadBytes(WKRReader* r, uint32_t* length, int* isNull)
{
	uint32_t count = WKRReadU32(r);
	uint32_t padded;
	const uint8_t* p;
	if (isNull != NULL)
		*isNull = 0;
	*length = 0;
	if (r->failed)
		return NULL;
	if (count == WKR_NULL_LENGTH) {
		if (isNull != NULL)
			*isNull = 1;
		return NULL;
	}
	padded = (count + 3u) & ~3u;
	if (padded < count) {
		r->failed = 1;
		return NULL;
	}
	p = take(r, padded);
	if (p == NULL)
		return NULL;
	*length = count;
	return p;
}

char* WKRReadCStringCopy(WKRReader* r)
{
	uint32_t length;
	int isNull;
	const uint8_t* p = WKRReadBytes(r, &length, &isNull);
	char* copy;
	if (r->failed || isNull)
		return NULL;
	copy = (char*) malloc((size_t) length + 1);
	if (copy == NULL) {
		r->failed = 1;
		return NULL;
	}
	if (length != 0)
		memcpy(copy, p, length);
	copy[length] = '\0';
	return copy;
}

void WKRReadRect(WKRReader* r, double* x, double* y, double* width, double* height)
{
	*x = WKRReadF64(r);
	*y = WKRReadF64(r);
	*width = WKRReadF64(r);
	*height = WKRReadF64(r);
}

int WKRReadHeader(WKRReader* r, WKRHeader* out)
{
	out->magic = WKRReadU32(r);
	out->version = WKRReadU32(r);
	out->serial = WKRReadU32(r);
	out->replyTo = WKRReadU32(r);
	out->viewID = WKRReadU32(r);
	out->flags = WKRReadU32(r);
	if (r->failed || out->magic != WKR_MAGIC || out->version != WKR_PROTOCOL_VERSION) {
		r->failed = 1;
		return 0;
	}
	return 1;
}
