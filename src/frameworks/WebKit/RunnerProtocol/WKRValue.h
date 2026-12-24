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

// Script values in message bodies (the WKR_MSG_SCRIPT_* messages of WKRProtocol.h), in the wire
// format of WKRWire.h. A value is a u32 tag followed by:
//
//   UNDEFINED, NULL   nothing
//   BOOL              u32 0 or 1
//   NUMBER            f64
//   DATE              f64 seconds since 2001-01-01 00:00:00 UTC
//   STRING            bytes (UTF-8, may contain NUL)
//   ARRAY             u32 count, then count values
//   DICTIONARY        u32 count, then count pairs of a string key and a value
//   OBJECT            an object that lives at the sender: u32 handle, string class names (nearest
//                     first, separated by ':'), u32 flags (WKR_OBJECT_*), u32 method count and that
//                     many pairs (string method name, u32 argument count), u32 key count and that
//                     many strings. A method name is in selector form, as WebKit's bridge matches
//                     script names against it. The counts are 0 except for a client's objects.
//   REF               an object of the receiver that the sender holds a handle of: u32 handle
//
// Each OBJECT sent counts as one reference to the handle; the receiver gives references back with
// WKR_MSG_SCRIPT_RELEASE(_CLIENT). Handle 0 as a REF is the window object of the main frame.

#ifndef WKR_VALUE_H
#define WKR_VALUE_H

#include "WKRWire.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
	WKR_VALUE_UNDEFINED = 0,
	WKR_VALUE_NULL = 1,
	WKR_VALUE_BOOL = 2,
	WKR_VALUE_NUMBER = 3,
	WKR_VALUE_DATE = 4,
	WKR_VALUE_STRING = 5,
	WKR_VALUE_ARRAY = 6,
	WKR_VALUE_DICTIONARY = 7,
	WKR_VALUE_OBJECT = 8,
	WKR_VALUE_REF = 9
};

// OBJECT flags: which of the informal WebScripting methods the client's object implements.
#define WKR_OBJECT_UNDEFINED_METHOD 0x1u  // invokeUndefinedMethodFromWebScript:withArguments:
#define WKR_OBJECT_DEFAULT_METHOD 0x2u    // invokeDefaultMethodWithArguments:
#define WKR_OBJECT_UNDEFINED_KEY 0x4u     // valueForUndefinedKey: or setValue:forUndefinedKey:

// Deeper values are refused by the reader, so a cyclic collection cannot be sent.
#define WKR_VALUE_MAX_DEPTH 32u

// WKR_MSG_SCRIPT_CALL operation
enum {
	WKR_SCRIPT_EVAL_STRING = 1,   // name: script; as stringByEvaluatingJavaScriptFromString:
	WKR_SCRIPT_EVAL = 2,          // name: script; evaluateWebScript:
	WKR_SCRIPT_CALL_METHOD = 3,   // name: method, values: arguments
	WKR_SCRIPT_GET_KEY = 4,       // name: key
	WKR_SCRIPT_SET_KEY = 5,       // name: key, one value
	WKR_SCRIPT_REMOVE_KEY = 6,    // name: key
	WKR_SCRIPT_GET_INDEX = 7,     // index
	WKR_SCRIPT_SET_INDEX = 8,     // index, one value
	WKR_SCRIPT_DESCRIBE = 9       // stringRepresentation
};

// WKR_MSG_SCRIPT_CLIENT_CALL operation
enum {
	WKR_CLIENT_INVOKE = 1,            // an exported method
	WKR_CLIENT_GET_KEY = 2,           // an exported property
	WKR_CLIENT_SET_KEY = 3,
	WKR_CLIENT_GET_UNDEFINED_KEY = 4, // valueForUndefinedKey:
	WKR_CLIENT_SET_UNDEFINED_KEY = 5,
	WKR_CLIENT_INVOKE_UNDEFINED = 6,  // invokeUndefinedMethodFromWebScript:withArguments:
	WKR_CLIENT_INVOKE_DEFAULT = 7,    // invokeDefaultMethodWithArguments:
	WKR_CLIENT_DESCRIBE = 8
};

typedef struct WKRValue {
	uint32_t tag;
	double number;           // BOOL (0 or 1), NUMBER, DATE
	const uint8_t* string;   // STRING, and the class names of an OBJECT; points into the reader
	uint32_t length;         // of string
	uint32_t count;          // ARRAY, DICTIONARY; method count of an OBJECT
	uint32_t handle;         // OBJECT, REF
	uint32_t flags;          // OBJECT
} WKRValue;

void WKRValueWriteUndefined(WKRWriter* w);
void WKRValueWriteNull(WKRWriter* w);
void WKRValueWriteBool(WKRWriter* w, int v);
void WKRValueWriteNumber(WKRWriter* w, double v);
void WKRValueWriteDate(WKRWriter* w, double secondsSince2001);
void WKRValueWriteString(WKRWriter* w, const void* utf8, uint32_t length);
// The count elements follow (for a dictionary, each a WKRWriteBytes key and a value).
void WKRValueWriteArray(WKRWriter* w, uint32_t count);
void WKRValueWriteDictionary(WKRWriter* w, uint32_t count);
// The method entries (WKRWriteCString, WKRWriteU32) follow, then the u32 key count and the keys.
void WKRValueWriteObject(WKRWriter* w, uint32_t handle, const char* classNames, uint32_t flags, uint32_t methodCount);
void WKRValueWriteRef(WKRWriter* w, uint32_t handle);

// Reads a tag and its fixed fields at the given depth (0 for a top-level value). The elements of an
// array or dictionary, and the methods and keys of an object, are read by the caller. Returns 0, and
// marks the reader failed, on malformed input, a count the body cannot hold, or too deep a value.
int WKRValueRead(WKRReader* r, WKRValue* out, unsigned depth);
// Reads a count of items of at least 4 bytes each, refusing one the body cannot hold.
uint32_t WKRValueReadCount(WKRReader* r);
// Consumes one whole value with its elements (and an object's methods and keys), checking it.
// Returns 0, and marks the reader failed, if it is malformed.
int WKRValueSkip(WKRReader* r);

#ifdef __cplusplus
}
#endif

#endif
