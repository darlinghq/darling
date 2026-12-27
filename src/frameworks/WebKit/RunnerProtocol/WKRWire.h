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

// Encoding and decoding of message bodies in the wire format of WKRProtocol.h. The values are
// assembled from and split into bytes with shifts, so the same code is right on little- and
// big-endian processors.

#ifndef WKR_WIRE_H
#define WKR_WIRE_H

#include <stddef.h>
#include <stdint.h>
#include "WKRProtocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WKRWriter {
	uint8_t* bytes;
	uint32_t length;
	uint32_t capacity;
	int failed;          // an allocation failed or the body grew past WKR_BODY_MAX
} WKRWriter;

typedef struct WKRReader {
	const uint8_t* bytes;
	uint32_t length;
	uint32_t offset;
	int failed;          // a read ran past the end or met a malformed value
} WKRReader;

// The common header, as decoded.
typedef struct WKRHeader {
	uint32_t magic;
	uint32_t version;
	uint32_t serial;
	uint32_t replyTo;
	uint32_t viewID;
	uint32_t flags;
} WKRHeader;

void WKRWriterInit(WKRWriter* w);
void WKRWriterFree(WKRWriter* w);
// Writes the common header (magic and version filled in).
void WKRWriteHeader(WKRWriter* w, uint32_t serial, uint32_t replyTo, uint32_t viewID, uint32_t flags);
void WKRWriteU32(WKRWriter* w, uint32_t v);
void WKRWriteI32(WKRWriter* w, int32_t v);
void WKRWriteU64(WKRWriter* w, uint64_t v);
void WKRWriteI64(WKRWriter* w, int64_t v);
void WKRWriteF64(WKRWriter* w, double v);
// A null pointer is written as a null string or blob.
void WKRWriteBytes(WKRWriter* w, const void* bytes, uint32_t length);
void WKRWriteNullBytes(WKRWriter* w);
void WKRWriteCString(WKRWriter* w, const char* utf8);
void WKRWriteRect(WKRWriter* w, double x, double y, double width, double height);

void WKRReaderInit(WKRReader* r, const void* bytes, uint32_t length);
// Reads and checks the common header: the magic and the major version must match.
int WKRReadHeader(WKRReader* r, WKRHeader* out);
uint32_t WKRReadU32(WKRReader* r);
int32_t WKRReadI32(WKRReader* r);
uint64_t WKRReadU64(WKRReader* r);
int64_t WKRReadI64(WKRReader* r);
double WKRReadF64(WKRReader* r);
// Points into the reader's buffer; *isNull is set for a null string or blob (isNull may be NULL).
const uint8_t* WKRReadBytes(WKRReader* r, uint32_t* length, int* isNull);
// A malloc'ed, NUL-terminated copy, or NULL for a null string (or on failure).
char* WKRReadCStringCopy(WKRReader* r);
void WKRReadRect(WKRReader* r, double* x, double* y, double* width, double* height);

#ifdef __cplusplus
}
#endif

#endif
