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

#include "WKRLegacyWire.h"

void WKRWriteFrameRef(WKRWriter* w, uint32_t frameID, uint32_t parentID, const char* name)
{
	WKRWriteU32(w, frameID);
	WKRWriteU32(w, parentID);
	WKRWriteCString(w, name);
}

void WKRReadFrameRef(WKRReader* r, WKRFrameRef* out)
{
	out->frameID = WKRReadU32(r);
	out->parentID = WKRReadU32(r);
	out->name = WKRReadCStringCopy(r);
	if (out->frameID == 0)
		r->failed = 1;
}

uint32_t WKRReadCount(WKRReader* r, uint32_t minimumSize)
{
	uint32_t count = WKRReadU32(r);
	if (r->failed || (minimumSize != 0 && count > (r->length - r->offset) / minimumSize)) {
		r->failed = 1;
		return 0;
	}
	return count;
}
