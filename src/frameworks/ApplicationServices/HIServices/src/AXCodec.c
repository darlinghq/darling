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
#include "AXCodec.h"
#include "AXUIElementInternal.h"
#include <HIServices/AXTextMarker.h>
#include <HIServices/AXValue.h>
#include <CoreGraphics/CGGeometry.h>
#include <stdlib.h>
#include <string.h>

// --- Writing ---

Boolean axWriteBytes(AXWriter *writer, const void *bytes, size_t length)
{
	if (length > kAXCodecMaxLength - writer->length)
		return false;
	if (length > writer->capacity - writer->length) {
		size_t capacity = writer->capacity < 256 ? 256 : writer->capacity;
		while (capacity - writer->length < length)
			capacity *= 2;
		UInt8 *grown = realloc(writer->bytes, capacity);
		if (grown == NULL)
			return false;
		writer->bytes = grown;
		writer->capacity = capacity;
	}
	memcpy(writer->bytes + writer->length, bytes, length);
	writer->length += length;
	return true;
}

static Boolean writeByte(AXWriter *writer, UInt8 byte)
{
	return axWriteBytes(writer, &byte, 1);
}

static Boolean write32(AXWriter *writer, UInt32 value)
{
	value = CFSwapInt32HostToLittle(value);
	return axWriteBytes(writer, &value, sizeof value);
}

static Boolean write64(AXWriter *writer, uint64_t value)
{
	value = CFSwapInt64HostToLittle(value);
	return axWriteBytes(writer, &value, sizeof value);
}

static Boolean writeDouble(AXWriter *writer, double value)
{
	uint64_t bits;
	memcpy(&bits, &value, sizeof bits);
	return write64(writer, bits);
}

static Boolean writeData(AXWriter *writer, const UInt8 *bytes, CFIndex length)
{
	return length <= kAXCodecMaxLength && write32(writer, (UInt32) length) && axWriteBytes(writer, bytes, length);
}

static Boolean writeString(AXWriter *writer, CFStringRef string)
{
	CFIndex length = CFStringGetLength(string);
	if (length > kAXCodecMaxLength || !write32(writer, (UInt32) length))
		return false;
	for (CFIndex i = 0; i < length;) {
		UniChar units[256];
		CFIndex count = length - i < 256 ? length - i : 256;
		CFStringGetCharacters(string, CFRangeMake(i, count), units);
		for (CFIndex k = 0; k < count; k++)
			units[k] = CFSwapInt16HostToLittle(units[k]);
		if (!axWriteBytes(writer, units, count * sizeof(UniChar)))
			return false;
		i += count;
	}
	return true;
}

static AXError writeValue(AXWriter *writer, CFTypeRef value, int depth);

static AXError done(Boolean written)
{
	return written ? kAXErrorSuccess : kAXErrorFailure;
}

typedef struct {
	AXWriter *writer;
	int depth;
	// Leaves out what cannot be sent
	Boolean lenient;
	UInt32 count;
	AXError error;
} DictionaryContext;

static void writeEntry(const void *key, const void *value, void *info)
{
	DictionaryContext *context = info;
	AXWriter *writer = context->writer;
	size_t start = writer->length;

	if (context->error != kAXErrorSuccess)
		return;
	AXError error = kAXErrorIllegalArgument;
	if (key != NULL && CFGetTypeID(key) == CFStringGetTypeID())
		error = writeString(writer, key) ? writeValue(writer, value, context->depth) : kAXErrorFailure;
	if (error == kAXErrorSuccess) {
		context->count++;
	} else if (context->lenient && error != kAXErrorFailure) {
		writer->length = start;
	} else {
		context->error = error;
	}
}

static AXError writeDictionary(AXWriter *writer, CFDictionaryRef dictionary, int depth, Boolean lenient)
{
	DictionaryContext context = { writer, depth, lenient, 0, kAXErrorSuccess };
	size_t start = writer->length;

	if (!write32(writer, 0))
		return kAXErrorFailure;
	if (CFDictionaryGetCount(dictionary) > kAXCodecMaxEntries)
		return kAXErrorIllegalArgument;
	CFDictionaryApplyFunction(dictionary, writeEntry, &context);
	UInt32 count = CFSwapInt32HostToLittle(context.count);
	memcpy(writer->bytes + start, &count, sizeof count);
	return context.error;
}

static AXError writeArray(AXWriter *writer, CFArrayRef array, int depth)
{
	CFIndex count = CFArrayGetCount(array);
	if (count > kAXCodecMaxLength || !write32(writer, (UInt32) count))
		return kAXErrorFailure;
	for (CFIndex i = 0; i < count; i++) {
		AXError error = writeValue(writer, CFArrayGetValueAtIndex(array, i), depth);
		if (error != kAXErrorSuccess)
			return error;
	}
	return kAXErrorSuccess;
}

static AXError writeAttributedString(AXWriter *writer, CFAttributedStringRef string, int depth)
{
	CFIndex length = CFAttributedStringGetLength(string);
	if (!writeString(writer, CFAttributedStringGetString(string)))
		return kAXErrorFailure;
	size_t start = writer->length;
	UInt32 runs = 0;
	if (!write32(writer, 0))
		return kAXErrorFailure;
	for (CFIndex i = 0; i < length; runs++) {
		CFRange run;
		CFDictionaryRef attributes = CFAttributedStringGetAttributes(string, i, &run);
		CFIndex end = run.location + run.length;
		if (!write32(writer, (UInt32) (end - i)))
			return kAXErrorFailure;
		AXError error = attributes != NULL ? writeDictionary(writer, attributes, depth, true) : done(write32(writer, 0));
		if (error != kAXErrorSuccess)
			return error;
		i = end;
	}
	runs = CFSwapInt32HostToLittle(runs);
	memcpy(writer->bytes + start, &runs, sizeof runs);
	return kAXErrorSuccess;
}

static Boolean writeAXValue(AXWriter *writer, AXValueRef value)
{
	AXValueType type = AXValueGetType(value);
	CGPoint point;
	CGSize size;
	CGRect rect;
	CFRange range;
	AXError error;

	if (!writeByte(writer, (UInt8) type))
		return false;
	switch (type) {
		case kAXValueTypeCGPoint:
			AXValueGetValue(value, type, &point);
			return writeDouble(writer, point.x) && writeDouble(writer, point.y);
		case kAXValueTypeCGSize:
			AXValueGetValue(value, type, &size);
			return writeDouble(writer, size.width) && writeDouble(writer, size.height);
		case kAXValueTypeCGRect:
			AXValueGetValue(value, type, &rect);
			return writeDouble(writer, rect.origin.x) && writeDouble(writer, rect.origin.y) &&
				writeDouble(writer, rect.size.width) && writeDouble(writer, rect.size.height);
		case kAXValueTypeCFRange:
			AXValueGetValue(value, type, &range);
			return write64(writer, (int64_t) range.location) && write64(writer, (int64_t) range.length);
		default:
			AXValueGetValue(value, kAXValueTypeAXError, &error);
			return write32(writer, (UInt32) error);
	}
}

static AXError writeElement(AXWriter *writer, AXUIElementRef element)
{
	if (element->systemWide || element->pid != writer->pid ||
			(element->token != 0 && element->pidVersion != writer->pidVersion))
		return kAXErrorInvalidUIElement;
	return done(writeByte(writer, 'e') && write64(writer, element->token));
}

static AXError writeNumber(AXWriter *writer, CFNumberRef number)
{
	if (CFNumberIsFloatType(number)) {
		double value;
		CFNumberGetValue(number, kCFNumberDoubleType, &value);
		return done(writeByte(writer, 'd') && writeDouble(writer, value));
	}
	int64_t value = 0;
	CFNumberGetValue(number, kCFNumberSInt64Type, &value);
	if (value < 0) {
		// An unsigned number that is too large also gives a negative one, and no error
		const int zero = 0;
		CFNumberRef other = CFNumberCreate(NULL, kCFNumberIntType, &zero);
		CFComparisonResult order = CFNumberCompare(number, other, NULL);
		CFRelease(other);
		if (order != kCFCompareLessThan)
			return kAXErrorIllegalArgument;
	}
	return done(writeByte(writer, 'i') && write64(writer, value));
}

static AXError writeURL(AXWriter *writer, CFURLRef url)
{
	CFURLRef absolute = CFURLCopyAbsoluteURL(url);
	if (absolute == NULL)
		return kAXErrorIllegalArgument;
	Boolean written = writeByte(writer, 'u') && writeString(writer, CFURLGetString(absolute));
	CFRelease(absolute);
	return done(written);
}

static Boolean writeMarker(AXWriter *writer, AXTextMarkerRef marker)
{
	return writeData(writer, AXTextMarkerGetBytePtr(marker), AXTextMarkerGetLength(marker));
}

static Boolean writeMarkerRange(AXWriter *writer, AXTextMarkerRangeRef range)
{
	AXTextMarkerRef start = AXTextMarkerRangeCopyStartMarker(range), end = AXTextMarkerRangeCopyEndMarker(range);
	Boolean written = writeByte(writer, 'r') && writeMarker(writer, start) && writeMarker(writer, end);
	CFRelease(start);
	CFRelease(end);
	return written;
}

// depth: how many levels of values may still be in this one
static AXError writeValue(AXWriter *writer, CFTypeRef value, int depth)
{
	if (value == NULL)
		return done(writeByte(writer, 'n'));

	CFTypeID type = CFGetTypeID(value);
	if (type == CFStringGetTypeID())
		return done(writeByte(writer, 's') && writeString(writer, value));
	if (type == CFNumberGetTypeID())
		return writeNumber(writer, value);
	if (type == CFBooleanGetTypeID())
		return done(writeByte(writer, CFBooleanGetValue(value) ? 't' : 'f'));
	if (type == AXUIElementGetTypeID())
		return writeElement(writer, value);
	if (type == AXValueGetTypeID())
		return done(writeByte(writer, 'v') && writeAXValue(writer, value));
	if (type == CFNullGetTypeID())
		return done(writeByte(writer, 'n'));
	if (type == CFDataGetTypeID())
		return done(writeByte(writer, 'b') && writeData(writer, CFDataGetBytePtr(value), CFDataGetLength(value)));
	if (type == CFDateGetTypeID())
		return done(writeByte(writer, 'D') && writeDouble(writer, CFDateGetAbsoluteTime(value)));
	if (type == CFURLGetTypeID())
		return writeURL(writer, value);
	if (type == AXTextMarkerGetTypeID())
		return done(writeByte(writer, 'k') && writeMarker(writer, value));
	if (type == AXTextMarkerRangeGetTypeID())
		return done(writeMarkerRange(writer, value));

	if (depth == 0)
		return kAXErrorIllegalArgument;
	if (type == CFArrayGetTypeID())
		return writeByte(writer, 'a') ? writeArray(writer, value, depth - 1) : kAXErrorFailure;
	if (type == CFDictionaryGetTypeID())
		return writeByte(writer, 'm') ? writeDictionary(writer, value, depth - 1, false) : kAXErrorFailure;
	if (type == CFAttributedStringGetTypeID())
		return writeByte(writer, 'A') ? writeAttributedString(writer, value, depth - 1) : kAXErrorFailure;
	return kAXErrorIllegalArgument;
}

AXError axWriteValue(AXWriter *writer, CFTypeRef value)
{
	return writeValue(writer, value, kAXCodecMaxDepth);
}

// --- Reading ---

static size_t left(const AXReader *reader)
{
	return reader->end - reader->next;
}

Boolean axReadBytes(AXReader *reader, void *bytes, size_t length)
{
	if (length > left(reader))
		return false;
	memcpy(bytes, reader->next, length);
	reader->next += length;
	return true;
}

static Boolean read32(AXReader *reader, UInt32 *value)
{
	if (!axReadBytes(reader, value, sizeof *value))
		return false;
	*value = CFSwapInt32LittleToHost(*value);
	return true;
}

static Boolean read64(AXReader *reader, uint64_t *value)
{
	if (!axReadBytes(reader, value, sizeof *value))
		return false;
	*value = CFSwapInt64LittleToHost(*value);
	return true;
}

static Boolean readDouble(AXReader *reader, double *value)
{
	uint64_t bits;
	if (!read64(reader, &bits))
		return false;
	memcpy(value, &bits, sizeof bits);
	return true;
}

static Boolean readCGFloat(AXReader *reader, CGFloat *value)
{
	double number;
	if (!readDouble(reader, &number))
		return false;
	*value = (CGFloat) number;
	return true;
}

static Boolean readIndex(AXReader *reader, CFIndex *value)
{
	uint64_t number;
	if (!read64(reader, &number))
		return false;
	*value = (CFIndex) (int64_t) number;
	return *value == (int64_t) number;
}

// The length is compared with what is left before anything is allocated or read
static const UInt8 *readData(AXReader *reader, UInt32 *length)
{
	if (!read32(reader, length) || *length > left(reader))
		return NULL;
	const UInt8 *bytes = reader->next;
	reader->next += *length;
	return bytes;
}

static CFStringRef readString(AXReader *reader)
{
	UInt32 length;
	if (!read32(reader, &length) || length > left(reader) / sizeof(UniChar))
		return NULL;
	UniChar buffer[256];
	UniChar *units = length <= 256 ? buffer : malloc(length * sizeof(UniChar));
	if (units == NULL)
		return NULL;
	axReadBytes(reader, units, length * sizeof(UniChar));
	for (UInt32 i = 0; i < length; i++)
		units[i] = CFSwapInt16LittleToHost(units[i]);
	CFStringRef string = CFStringCreateWithCharacters(NULL, units, length);
	if (units != buffer)
		free(units);
	return string;
}

static CFTypeRef readValue(AXReader *reader, int depth);

static CFArrayRef readArray(AXReader *reader, int depth)
{
	UInt32 count;
	// A value has at least one byte
	if (!read32(reader, &count) || count > left(reader))
		return NULL;
	CFMutableArrayRef array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	while (count-- > 0) {
		CFTypeRef value = readValue(reader, depth);
		if (value == NULL) {
			CFRelease(array);
			return NULL;
		}
		CFArrayAppendValue(array, value);
		CFRelease(value);
	}
	return array;
}

static CFDictionaryRef readDictionary(AXReader *reader, int depth)
{
	UInt32 count;
	// A key has at least four bytes, a value one
	if (!read32(reader, &count) || count > kAXCodecMaxEntries || count > left(reader) / 5)
		return NULL;
	CFMutableDictionaryRef dictionary = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	while (count-- > 0) {
		CFStringRef key = readString(reader);
		CFTypeRef value = key != NULL && !CFDictionaryContainsKey(dictionary, key) ? readValue(reader, depth) : NULL;
		if (value != NULL) {
			CFDictionarySetValue(dictionary, key, value);
			CFRelease(value);
		}
		if (key != NULL)
			CFRelease(key);
		if (value == NULL) {
			CFRelease(dictionary);
			return NULL;
		}
	}
	return dictionary;
}

static CFAttributedStringRef readAttributedString(AXReader *reader, int depth)
{
	CFStringRef text = readString(reader);
	if (text == NULL)
		return NULL;
	CFMutableAttributedStringRef string = CFAttributedStringCreateMutable(NULL, 0);
	CFAttributedStringReplaceString(string, CFRangeMake(0, 0), text);
	CFIndex length = CFStringGetLength(text), position = 0;
	CFRelease(text);

	UInt32 runs, run;
	Boolean good = read32(reader, &runs);
	while (good && runs-- > 0) {
		good = read32(reader, &run) && run > 0 && run <= length - position;
		CFDictionaryRef attributes = good ? readDictionary(reader, depth) : NULL;
		good = attributes != NULL;
		if (good) {
			CFAttributedStringSetAttributes(string, CFRangeMake(position, run), attributes, true);
			CFRelease(attributes);
			position += run;
		}
	}
	if (!good || position != length) {
		CFRelease(string);
		return NULL;
	}
	return string;
}

static AXValueRef readAXValue(AXReader *reader)
{
	UInt8 type;
	CGPoint point;
	CGSize size;
	CGRect rect;
	CFRange range;
	UInt32 number;
	AXError error;

	if (!axReadBytes(reader, &type, 1))
		return NULL;
	switch (type) {
		case kAXValueTypeCGPoint:
			return readCGFloat(reader, &point.x) && readCGFloat(reader, &point.y) ? AXValueCreate(type, &point) : NULL;
		case kAXValueTypeCGSize:
			return readCGFloat(reader, &size.width) && readCGFloat(reader, &size.height) ? AXValueCreate(type, &size) :
				NULL;
		case kAXValueTypeCGRect:
			return readCGFloat(reader, &rect.origin.x) && readCGFloat(reader, &rect.origin.y) &&
				readCGFloat(reader, &rect.size.width) && readCGFloat(reader, &rect.size.height) ?
				AXValueCreate(type, &rect) : NULL;
		case kAXValueTypeCFRange:
			return readIndex(reader, &range.location) && readIndex(reader, &range.length) ?
				AXValueCreate(type, &range) : NULL;
		case kAXValueTypeAXError:
			if (!read32(reader, &number))
				return NULL;
			error = (AXError) number;
			return AXValueCreate(type, &error);
		default:
			return NULL;
	}
}

static AXTextMarkerRef readMarker(AXReader *reader)
{
	UInt32 length;
	const UInt8 *bytes = readData(reader, &length);
	return bytes != NULL ? AXTextMarkerCreate(NULL, bytes, length) : NULL;
}

static AXTextMarkerRangeRef readMarkerRange(AXReader *reader)
{
	AXTextMarkerRef start = readMarker(reader), end = start != NULL ? readMarker(reader) : NULL;
	AXTextMarkerRangeRef range = end != NULL ? AXTextMarkerRangeCreate(NULL, start, end) : NULL;
	if (start != NULL)
		CFRelease(start);
	if (end != NULL)
		CFRelease(end);
	return range;
}

static CFURLRef readURL(AXReader *reader)
{
	CFStringRef string = readString(reader);
	CFURLRef url = string != NULL ? CFURLCreateWithString(NULL, string, NULL) : NULL;
	if (string != NULL)
		CFRelease(string);
	return url;
}

static CFTypeRef readValue(AXReader *reader, int depth)
{
	UInt8 tag;
	UInt32 length;
	uint64_t integer;
	double number;
	const UInt8 *bytes;

	if (!axReadBytes(reader, &tag, 1))
		return NULL;
	switch (tag) {
		case 'n': return CFRetain(kCFNull);
		case 't': return CFRetain(kCFBooleanTrue);
		case 'f': return CFRetain(kCFBooleanFalse);
		case 'i': return read64(reader, &integer) ? CFNumberCreate(NULL, kCFNumberSInt64Type, &integer) : NULL;
		case 'd': return readDouble(reader, &number) ? CFNumberCreate(NULL, kCFNumberDoubleType, &number) : NULL;
		case 'D': return readDouble(reader, &number) ? CFDateCreate(NULL, number) : NULL;
		case 's': return readString(reader);
		case 'b':
			bytes = readData(reader, &length);
			return bytes != NULL ? CFDataCreate(NULL, bytes, length) : NULL;
		case 'u': return readURL(reader);
		case 'v': return readAXValue(reader);
		case 'e': return read64(reader, &integer) ? axElementCreate(reader->pid, reader->pidVersion, integer) : NULL;
		case 'k': return readMarker(reader);
		case 'r': return readMarkerRange(reader);
	}
	if (depth == 0)
		return NULL;
	switch (tag) {
		case 'a': return readArray(reader, depth - 1);
		case 'm': return readDictionary(reader, depth - 1);
		case 'A': return readAttributedString(reader, depth - 1);
		default: return NULL;
	}
}

CFTypeRef axReadValue(AXReader *reader)
{
	return readValue(reader, kAXCodecMaxDepth);
}
