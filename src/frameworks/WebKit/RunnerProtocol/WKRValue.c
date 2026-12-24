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

#include "WKRValue.h"
#include <string.h>

void WKRValueWriteUndefined(WKRWriter* w)
{
	WKRWriteU32(w, WKR_VALUE_UNDEFINED);
}

void WKRValueWriteNull(WKRWriter* w)
{
	WKRWriteU32(w, WKR_VALUE_NULL);
}

void WKRValueWriteBool(WKRWriter* w, int v)
{
	WKRWriteU32(w, WKR_VALUE_BOOL);
	WKRWriteU32(w, v ? 1 : 0);
}

void WKRValueWriteNumber(WKRWriter* w, double v)
{
	WKRWriteU32(w, WKR_VALUE_NUMBER);
	WKRWriteF64(w, v);
}

void WKRValueWriteDate(WKRWriter* w, double secondsSince2001)
{
	WKRWriteU32(w, WKR_VALUE_DATE);
	WKRWriteF64(w, secondsSince2001);
}

void WKRValueWriteString(WKRWriter* w, const void* utf8, uint32_t length)
{
	WKRWriteU32(w, WKR_VALUE_STRING);
	WKRWriteBytes(w, utf8 ? utf8 : "", utf8 ? length : 0);
}

void WKRValueWriteArray(WKRWriter* w, uint32_t count)
{
	WKRWriteU32(w, WKR_VALUE_ARRAY);
	WKRWriteU32(w, count);
}

void WKRValueWriteDictionary(WKRWriter* w, uint32_t count)
{
	WKRWriteU32(w, WKR_VALUE_DICTIONARY);
	WKRWriteU32(w, count);
}

void WKRValueWriteObject(WKRWriter* w, uint32_t handle, const char* classNames, uint32_t flags, uint32_t methodCount)
{
	WKRWriteU32(w, WKR_VALUE_OBJECT);
	WKRWriteU32(w, handle);
	WKRWriteCString(w, classNames ? classNames : "");
	WKRWriteU32(w, flags);
	WKRWriteU32(w, methodCount);
}

void WKRValueWriteRef(WKRWriter* w, uint32_t handle)
{
	WKRWriteU32(w, WKR_VALUE_REF);
	WKRWriteU32(w, handle);
}

uint32_t WKRValueReadCount(WKRReader* r)
{
	uint32_t count = WKRReadU32(r);
	if (!r->failed && count > (r->length - r->offset) / 4u) {
		r->failed = 1;
	}
	return r->failed ? 0 : count;
}

int WKRValueRead(WKRReader* r, WKRValue* out, unsigned depth)
{
	int isNull = 0;

	memset(out, 0, sizeof(*out));
	if (depth >= WKR_VALUE_MAX_DEPTH) {
		r->failed = 1;
		return 0;
	}
	out->tag = WKRReadU32(r);
	switch (out->tag) {
	case WKR_VALUE_UNDEFINED:
	case WKR_VALUE_NULL:
		break;
	case WKR_VALUE_BOOL:
		out->number = WKRReadU32(r) ? 1 : 0;
		break;
	case WKR_VALUE_NUMBER:
	case WKR_VALUE_DATE:
		out->number = WKRReadF64(r);
		break;
	case WKR_VALUE_STRING:
		out->string = WKRReadBytes(r, &out->length, &isNull);
		if (isNull)
			r->failed = 1;
		break;
	case WKR_VALUE_ARRAY:
	case WKR_VALUE_DICTIONARY:
		out->count = WKRValueReadCount(r);
		break;
	case WKR_VALUE_OBJECT:
		out->handle = WKRReadU32(r);
		out->string = WKRReadBytes(r, &out->length, &isNull);
		out->flags = WKRReadU32(r);
		out->count = WKRValueReadCount(r);
		if (isNull || out->handle == 0)
			r->failed = 1;
		break;
	case WKR_VALUE_REF:
		out->handle = WKRReadU32(r);
		break;
	default:
		r->failed = 1;
		break;
	}
	return !r->failed;
}

static int skipValue(WKRReader* r, unsigned depth)
{
	WKRValue v;
	uint32_t i, count, length;

	if (!WKRValueRead(r, &v, depth))
		return 0;
	switch (v.tag) {
	case WKR_VALUE_ARRAY:
	case WKR_VALUE_DICTIONARY:
		for (i = 0; i < v.count && !r->failed; i++) {
			if (v.tag == WKR_VALUE_DICTIONARY)
				WKRReadBytes(r, &length, NULL);
			if (!skipValue(r, depth + 1))
				return 0;
		}
		break;
	case WKR_VALUE_OBJECT:
		for (i = 0; i < v.count && !r->failed; i++) {
			WKRReadBytes(r, &length, NULL);
			WKRReadU32(r);
		}
		count = WKRValueReadCount(r);
		for (i = 0; i < count && !r->failed; i++)
			WKRReadBytes(r, &length, NULL);
		break;
	default:
		break;
	}
	return !r->failed;
}

int WKRValueSkip(WKRReader* r)
{
	return skipValue(r, 0);
}
