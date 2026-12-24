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

// The serialized script values of the WKWebView messages (WKR_MSG_MODERN_*): what JavaScript can
// hand to Objective-C. A value is a u32 tag followed by
//
//   WKR_VALUE_NONE    nothing (undefined; no object in Objective-C)
//   WKR_VALUE_NULL    nothing
//   WKR_VALUE_BOOL    u32, 0 or 1
//   WKR_VALUE_NUMBER  f64
//   WKR_VALUE_STRING  string
//   WKR_VALUE_DATE    f64, seconds since 1970
//   WKR_VALUE_ARRAY   u32 count, then the values
//   WKR_VALUE_DICT    u32 count, then (string key, value) each
//
// Plain C, like the rest of RunnerProtocol.

#ifndef WKR_MODERN_H
#define WKR_MODERN_H

#include "WKRWire.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
	WKR_VALUE_NONE = 0,
	WKR_VALUE_NULL = 1,
	WKR_VALUE_BOOL = 2,
	WKR_VALUE_NUMBER = 3,
	WKR_VALUE_STRING = 4,
	WKR_VALUE_DATE = 5,
	WKR_VALUE_ARRAY = 6,
	WKR_VALUE_DICT = 7
};

// Arrays and dictionaries nest at most this deep.
#define WKR_VALUE_MAX_DEPTH 32

// Reads an element count; fails the reader (and returns 0) when the rest of the body cannot hold
// that many elements, so a bad count does not make the receiver allocate or loop for it.
uint32_t WKRModernReadCount(WKRReader* r);

// Consumes one value, checking it. Returns 0 (and fails the reader) if it is malformed.
int WKRSkipValue(WKRReader* r);

#ifdef __cplusplus
}
#endif

#endif
