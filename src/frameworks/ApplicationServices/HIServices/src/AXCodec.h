/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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
// The encoding of values in accessibility messages between processes. It is Darling's own.
//
// A value is a tag byte and its contents. All numbers are little-endian in every slice. Every byte of a message is read
// once and nothing refers to another part of it, so the work and the memory that a message can cause are bounded by its
// length. This is why it is not a binary property list, in which a small file can stand for a huge tree.
//
//   'n' null   't' true   'f' false
//   'i' integer          int64
//   'd' floating point   float64
//   'D' date             float64, seconds since 2001
//   's' string           uint32 length, then as many UTF-16 units
//   'b' data             uint32 length, then the bytes
//   'a' array            uint32 count, then the values
//   'm' dictionary       uint32 count (at most kAXCodecMaxEntries), then for each entry the key as in 's' without its
//                        tag, and the value; no key twice
//   'u' URL              the absolute URL as in 's' without its tag
//   'A' attributed string   the string as in 's' without its tag, uint32 count of runs, then for each run its uint32
//                        length (not 0; they add up to that of the string) and its attributes as in 'm' without its tag
//   'v' AXValue          uint8 AXValueType, then the numbers of the structure: float64 for a CGFloat, int64 for a
//                        CFIndex, int32 for an AXError. In a 32-bit slice a CGFloat that is too large becomes infinite,
//                        and a CFIndex that is too large is refused.
//   'e' AXUIElement      uint64 token. The process is not said: it is the one that serves the requests.
//   'k' text marker      as in 'b' without its tag
//   'r' text marker range   two markers without tags
#ifndef _AXCODEC_H_
#define _AXCODEC_H_

#include <CoreFoundation/CoreFoundation.h>
#include <HIServices/AXError.h>

#define AX_HIDDEN __attribute__((visibility("hidden")))

// The longest message, the deepest nesting of values and the largest dictionary that is written and read. A sender can
// choose keys that all have the same hash, and the time to read a dictionary then grows with the square of its size.
enum { kAXCodecMaxLength = 4 * 1024 * 1024, kAXCodecMaxDepth = 32, kAXCodecMaxEntries = 256 };

// Written or read so far. The process is the one that serves the requests: an element of any other one is neither
// written nor read.
typedef struct {
	UInt8 *bytes; // from malloc
	size_t length;
	size_t capacity;
	pid_t pid;
	UInt32 pidVersion;
} AXWriter;

typedef struct {
	const UInt8 *next;
	const UInt8 *end;
	pid_t pid;
	UInt32 pidVersion;
} AXReader;

// Appends a value (NULL counts as null). kAXErrorIllegalArgument if it has a type or a content that cannot be sent,
// kAXErrorInvalidUIElement for an element of another process, kAXErrorFailure if the message gets too long; what was
// written until then stays. An attribute of an attributed string that cannot be sent is left out, but more than
// kAXCodecMaxEntries of them in one run are an error.
AX_HIDDEN AXError axWriteValue(AXWriter *writer, CFTypeRef value);
AX_HIDDEN Boolean axWriteBytes(AXWriter *writer, const void *bytes, size_t length);

// Reads a value (Create rule), or returns NULL and leaves the reader anywhere if the bytes are not one as described
// above.
AX_HIDDEN CFTypeRef axReadValue(AXReader *reader);
AX_HIDDEN Boolean axReadBytes(AXReader *reader, void *bytes, size_t length);

#endif
