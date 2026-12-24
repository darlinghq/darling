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

#include "WKRModern.h"

uint32_t WKRModernReadCount(WKRReader* r)
{
	uint32_t count = WKRReadU32(r);
	// every element takes at least four bytes
	if (r->failed || count > (r->length - r->offset) / 4u)
	{
		r->failed = 1;
		return 0;
	}
	return count;
}

static int skipValue(WKRReader* r, int depth)
{
	uint32_t tag = WKRReadU32(r);
	uint32_t i, count, length;

	if (r->failed)
		return 0;
	switch (tag)
	{
		case WKR_VALUE_NONE:
		case WKR_VALUE_NULL:
			break;
		case WKR_VALUE_BOOL:
			WKRReadU32(r);
			break;
		case WKR_VALUE_NUMBER:
		case WKR_VALUE_DATE:
			WKRReadF64(r);
			break;
		case WKR_VALUE_STRING:
			WKRReadBytes(r, &length, NULL);
			break;
		case WKR_VALUE_ARRAY:
		case WKR_VALUE_DICT:
			if (depth >= WKR_VALUE_MAX_DEPTH)
			{
				r->failed = 1;
				return 0;
			}
			count = WKRModernReadCount(r);
			for (i = 0; i < count && !r->failed; i++)
			{
				if (tag == WKR_VALUE_DICT)
					WKRReadBytes(r, &length, NULL);
				if (!skipValue(r, depth + 1))
					return 0;
			}
			break;
		default:
			r->failed = 1;
			break;
	}
	return !r->failed;
}

int WKRSkipValue(WKRReader* r)
{
	return skipValue(r, 0);
}
