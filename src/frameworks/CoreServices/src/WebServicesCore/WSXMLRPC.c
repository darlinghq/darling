/* Copyright (C) 2026 Lubos Dolezel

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

#include "WSInternal.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

enum { maxDepth = 64 };
static const char base64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static Boolean appendEscaped(CFMutableStringRef out, CFStringRef string)
{
	if (!string || CFGetTypeID(string) != CFStringGetTypeID())
		return false;
	for (CFIndex i = 0; i < CFStringGetLength(string); ++i) {
		UniChar character = CFStringGetCharacterAtIndex(string, i);
		switch (character) {
			case '&': CFStringAppend(out, CFSTR("&amp;")); break;
			case '<': CFStringAppend(out, CFSTR("&lt;")); break;
			case '>': CFStringAppend(out, CFSTR("&gt;")); break;
			default:
				if (character < 32 && character != '\t' && character != '\n' && character != '\r')
					return false;
				CFStringAppendCharacters(out, &character, 1);
		}
	}
	return true;
}

static void appendBase64(CFMutableStringRef out, CFDataRef data)
{
	const UInt8* bytes = CFDataGetBytePtr(data);
	CFIndex length = CFDataGetLength(data);
	for (CFIndex i = 0; i < length;) {
		UInt8 first = bytes[i++];
		Boolean secondPresent = i < length;
		UInt8 second = secondPresent ? bytes[i++] : 0;
		Boolean thirdPresent = i < length;
		UInt8 third = thirdPresent ? bytes[i++] : 0;
		UniChar digits[] = { base64[first >> 2], base64[((first & 3) << 4) | (second >> 4)],
			secondPresent ? base64[((second & 15) << 2) | (third >> 6)] : '=',
			thirdPresent ? base64[third & 63] : '=' };
		CFStringAppendCharacters(out, digits, 4);
	}
}

static Boolean appendValue(CFMutableStringRef out, CFTypeRef value, const WSCodec* codec, unsigned depth);

static Boolean appendStruct(CFMutableStringRef out, CFDictionaryRef dict, const WSCodec* codec, unsigned depth)
{
	CFIndex count = CFDictionaryGetCount(dict);
	if (count < 0 || count > LONG_MAX / sizeof(void*))
		return false;
	const void** keys = count ? malloc(count * sizeof(*keys)) : NULL;
	if (count && !keys)
		return false;
	CFDictionaryGetKeysAndValues(dict, keys, NULL);
	CFStringAppend(out, CFSTR("<struct>"));
	Boolean ok = true;
	for (CFIndex i = 0; ok && i < count; ++i) {
		CFStringAppend(out, CFSTR("<member><name>"));
		ok = appendEscaped(out, keys[i]);
		CFStringAppend(out, CFSTR("</name>"));
		ok = ok && appendValue(out, CFDictionaryGetValue(dict, keys[i]), codec, depth + 1);
		CFStringAppend(out, CFSTR("</member>"));
	}
	free(keys);
	CFStringAppend(out, CFSTR("</struct>"));
	return ok;
}

static Boolean appendValue(CFMutableStringRef out, CFTypeRef value, const WSCodec* codec, unsigned depth)
{
	if (!value || depth > maxDepth)
		return false;
	CFStringAppend(out, CFSTR("<value>"));
	CFStringRef override = codec && codec->write ? codec->write(value, codec->info) : NULL;
	if (override) {
		CFStringAppend(out, override);
		CFRelease(override);
	} else {
		switch (WSGetWSTypeIDFromCFType(value)) {
			case eWSBooleanType:
				CFStringAppend(out, CFBooleanGetValue(value) ? CFSTR("<boolean>1</boolean>") : CFSTR("<boolean>0</boolean>"));
				break;
			case eWSIntegerType: {
				SInt32 number;
				if (!CFNumberGetValue(value, kCFNumberSInt32Type, &number))
					return false;
				CFStringAppendFormat(out, NULL, CFSTR("<i4>%d</i4>"), (int) number);
				break;
			}
			case eWSDoubleType: {
				double number;
				if (!CFNumberGetValue(value, kCFNumberDoubleType, &number) || !isfinite(number))
					return false;
				CFStringAppendFormat(out, NULL, CFSTR("<double>%.17g</double>"), number);
				break;
			}
			case eWSStringType:
				CFStringAppend(out, CFSTR("<string>"));
				if (!appendEscaped(out, value))
					return false;
				CFStringAppend(out, CFSTR("</string>"));
				break;
			case eWSDateType: {
				CFGregorianDate date = CFAbsoluteTimeGetGregorianDate(CFDateGetAbsoluteTime(value), NULL);
				CFStringAppendFormat(out, NULL, CFSTR("<dateTime.iso8601>%04d%02d%02dT%02d:%02d:%02d</dateTime.iso8601>"),
					(int) date.year, (int) date.month, (int) date.day, (int) date.hour, (int) date.minute, (int) date.second);
				break;
			}
			case eWSDataType:
				CFStringAppend(out, CFSTR("<base64>"));
				appendBase64(out, value);
				CFStringAppend(out, CFSTR("</base64>"));
				break;
			case eWSArrayType:
				CFStringAppend(out, CFSTR("<array><data>"));
				for (CFIndex i = 0; i < CFArrayGetCount(value); ++i) {
					if (!appendValue(out, CFArrayGetValueAtIndex(value, i), codec, depth + 1))
						return false;
				}
				CFStringAppend(out, CFSTR("</data></array>"));
				break;
			case eWSDictionaryType:
				if (!appendStruct(out, value, codec, depth))
					return false;
				break;
			default:
				return false;
		}
	}
	CFStringAppend(out, CFSTR("</value>"));
	return true;
}

CFDataRef WSXMLRPCRequest(CFStringRef method, CFDictionaryRef parameters, CFArrayRef order, const WSCodec* codec)
{
	if (!method || CFGetTypeID(method) != CFStringGetTypeID() ||
		(parameters && CFGetTypeID(parameters) != CFDictionaryGetTypeID()) ||
		(order && CFGetTypeID(order) != CFArrayGetTypeID()))
		return NULL;
	CFIndex count = parameters ? CFDictionaryGetCount(parameters) : 0;
	if ((order && CFArrayGetCount(order) != count) || (!order && count > 1))
		return NULL;
	const void* singleKey = NULL;
	if (count == 1 && !order)
		CFDictionaryGetKeysAndValues(parameters, &singleKey, NULL);
	CFMutableStringRef xml = CFStringCreateMutable(NULL, 0);
	if (!xml)
		return NULL;
	CFStringAppend(xml, CFSTR("<?xml version=\"1.0\" encoding=\"utf-8\"?><methodCall><methodName>"));
	Boolean ok = appendEscaped(xml, method);
	CFStringAppend(xml, CFSTR("</methodName><params>"));
	for (CFIndex i = 0; ok && i < count; ++i) {
		CFStringAppend(xml, CFSTR("<param>"));
		const void* key = order ? CFArrayGetValueAtIndex(order, i) : singleKey;
		ok = appendValue(xml, CFDictionaryGetValue(parameters, key), codec, 0);
		CFStringAppend(xml, CFSTR("</param>"));
	}
	CFStringAppend(xml, CFSTR("</params></methodCall>"));
	CFDataRef data = ok ? CFStringCreateExternalRepresentation(NULL, xml, kCFStringEncodingUTF8, 0) : NULL;
	CFRelease(xml);
	return data;
}

CFDataRef WSXMLRPCReply(CFTypeRef value, Boolean fault, const WSCodec* codec)
{
	CFMutableStringRef xml = CFStringCreateMutable(NULL, 0);
	if (!xml)
		return NULL;
	CFStringAppend(xml, fault ? CFSTR("<?xml version=\"1.0\" encoding=\"utf-8\"?><methodResponse><fault>") :
		CFSTR("<?xml version=\"1.0\" encoding=\"utf-8\"?><methodResponse><params><param>"));
	Boolean ok = appendValue(xml, value, codec, 0);
	CFStringAppend(xml, fault ? CFSTR("</fault></methodResponse>") : CFSTR("</param></params></methodResponse>"));
	CFDataRef data = ok ? CFStringCreateExternalRepresentation(NULL, xml, kCFStringEncodingUTF8, 0) : NULL;
	CFRelease(xml);
	return data;
}

static CFStringRef elementName(CFXMLTreeRef tree)
{
	if (!tree)
		return NULL;
	CFXMLNodeRef node = CFXMLTreeGetNode(tree);
	return CFXMLNodeGetTypeCode(node) == kCFXMLNodeTypeElement ? CFXMLNodeGetString(node) : NULL;
}

static CFXMLTreeRef child(CFXMLTreeRef tree, CFStringRef name)
{
	if (!tree)
		return NULL;
	for (CFXMLTreeRef item = CFTreeGetFirstChild(tree); item; item = CFTreeGetNextSibling(item)) {
		CFStringRef tag = elementName(item);
		if (tag && (!name || CFEqual(tag, name)))
			return item;
	}
	return NULL;
}

static CFStringRef copyText(CFXMLTreeRef tree)
{
	if (!tree)
		return NULL;
	CFMutableStringRef result = CFStringCreateMutable(NULL, 0);
	if (!result)
		return NULL;
	for (CFXMLTreeRef item = CFTreeGetFirstChild(tree); item; item = CFTreeGetNextSibling(item)) {
		CFXMLNodeRef node = CFXMLTreeGetNode(item);
		CFXMLNodeTypeCode type = CFXMLNodeGetTypeCode(node);
		CFStringRef text = CFXMLNodeGetString(node);
		if (type == kCFXMLNodeTypeText || type == kCFXMLNodeTypeCDATASection || type == kCFXMLNodeTypeWhitespace) {
			if (text)
				CFStringAppend(result, text);
		} else if (type == kCFXMLNodeTypeEntityReference && text) {
			CFStringRef entity = CFStringCreateWithFormat(NULL, NULL, CFSTR("&%@;"), text);
			CFStringRef value = CFXMLCreateStringByUnescapingEntities(NULL, entity, NULL);
			CFRelease(entity);
			if (value) {
				CFStringAppend(result, value);
				CFRelease(value);
			}
		}
	}
	return result;
}

static CFTypeRef readValue(CFXMLTreeRef tree, CFXMLTreeRef root, const WSCodec* codec, unsigned depth);

static CFTypeRef readStruct(CFXMLTreeRef tree, CFXMLTreeRef root, const WSCodec* codec, unsigned depth)
{
	CFMutableDictionaryRef dict = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!dict)
		return NULL;
	for (CFXMLTreeRef item = CFTreeGetFirstChild(tree); item; item = CFTreeGetNextSibling(item)) {
		CFStringRef tag = elementName(item);
		if (!tag)
			continue;
		CFStringRef key = copyText(child(item, CFSTR("name")));
		CFTypeRef value = readValue(child(item, CFSTR("value")), root, codec, depth + 1);
		if (!key || !value || !CFEqual(tag, CFSTR("member"))) {
			if (key) CFRelease(key);
			if (value) CFRelease(value);
			CFRelease(dict);
			return NULL;
		}
		CFDictionarySetValue(dict, key, value);
		CFRelease(key);
		CFRelease(value);
	}
	return dict;
}

static CFArrayRef readArray(CFXMLTreeRef data, CFXMLTreeRef root, const WSCodec* codec, unsigned depth)
{
	if (!data)
		return NULL;
	CFMutableArrayRef array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!array)
		return NULL;
	for (CFXMLTreeRef item = CFTreeGetFirstChild(data); item; item = CFTreeGetNextSibling(item)) {
		CFStringRef tag = elementName(item);
		if (!tag)
			continue;
		CFTypeRef value = CFEqual(tag, CFSTR("value")) ? readValue(item, root, codec, depth + 1) : NULL;
		if (!value) {
			CFRelease(array);
			return NULL;
		}
		CFArrayAppendValue(array, value);
		CFRelease(value);
	}
	return array;
}

static CFDataRef readBase64(CFStringRef text)
{
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	if (!data)
		return NULL;
	int bits = 0;
	unsigned value = 0;
	unsigned padded = 0, digits = 0;
	for (CFIndex i = 0; i < CFStringGetLength(text); ++i) {
		UniChar c = CFStringGetCharacterAtIndex(text, i);
		if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
			continue;
		if (c == '=') {
			if (++padded > 2)
				goto invalid;
			continue;
		}
		const char* digit = c < 128 && c ? strchr(base64, c) : NULL;
		if (!digit || padded)
			goto invalid;
		++digits;
		value = (value << 6) | (unsigned) (digit - base64);
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			UInt8 byte = value >> bits;
			CFDataAppendBytes(data, &byte, 1);
		}
	}
	if ((digits + padded) % 4 == 0 && (bits == 0 || (value & ((1u << bits) - 1)) == 0))
		return data;
invalid:
	CFRelease(data);
	return NULL;
}

static CFTypeRef readScalar(CFStringRef tag, CFStringRef text)
{
	if (CFEqual(tag, CFSTR("string")))
		return CFRetain(text);
	if (CFEqual(tag, CFSTR("boolean"))) {
		if (CFEqual(text, CFSTR("1"))) return CFRetain(kCFBooleanTrue);
		if (CFEqual(text, CFSTR("0"))) return CFRetain(kCFBooleanFalse);
		return NULL;
	}
	if (CFEqual(tag, CFSTR("base64")))
		return readBase64(text);
	char buffer[128];
	if (!CFStringGetCString(text, buffer, sizeof(buffer), kCFStringEncodingASCII) || !*buffer)
		return NULL;
	if (CFEqual(tag, CFSTR("dateTime.iso8601"))) {
		int year, month, day, hour, minute, seconds, consumed = 0;
		if (sscanf(buffer, "%4d%2d%2dT%2d:%2d:%2d%n", &year, &month, &day, &hour, &minute, &seconds, &consumed) != 6 ||
			consumed != 17 || buffer[consumed] != 0)
			return NULL;
		CFGregorianDate date = { year, month, day, hour, minute, seconds };
		return CFGregorianDateIsValid(date, kCFGregorianAllUnits) ?
			CFDateCreate(NULL, CFGregorianDateGetAbsoluteTime(date, NULL)) : NULL;
	}
	char* end;
	errno = 0;
	if (CFEqual(tag, CFSTR("int")) || CFEqual(tag, CFSTR("i4"))) {
		long long parsed = strtoll(buffer, &end, 10);
		if (errno || end == buffer || *end || parsed < INT32_MIN || parsed > INT32_MAX)
			return NULL;
		SInt32 number = parsed;
		return CFNumberCreate(NULL, kCFNumberSInt32Type, &number);
	}
	if (CFEqual(tag, CFSTR("double"))) {
		double number = strtod(buffer, &end);
		return errno || end == buffer || *end || !isfinite(number) ? NULL : CFNumberCreate(NULL, kCFNumberDoubleType, &number);
	}
	return NULL;
}

static CFTypeRef readValue(CFXMLTreeRef tree, CFXMLTreeRef root, const WSCodec* codec, unsigned depth)
{
	if (!tree || depth > maxDepth)
		return NULL;
	CFXMLTreeRef item = child(tree, NULL);
	if (!item)
		return copyText(tree);
	if (codec && codec->read) {
		CFTypeRef result = codec->read(root, item, codec->info);
		if (result)
			return result;
	}
	CFStringRef tag = elementName(item);
	if (CFEqual(tag, CFSTR("struct"))) return readStruct(item, root, codec, depth);
	if (CFEqual(tag, CFSTR("array"))) return readArray(child(item, CFSTR("data")), root, codec, depth);
	CFStringRef text = copyText(item);
	CFTypeRef result = text ? readScalar(tag, text) : NULL;
	if (text)
		CFRelease(text);
	return result;
}

static CFDictionaryRef readReply(CFXMLTreeRef root, CFXMLTreeRef document, const WSCodec* codec)
{
	CFXMLTreeRef fault = child(root, CFSTR("fault"));
	CFXMLTreeRef params = child(root, CFSTR("params"));
	CFXMLTreeRef wrapped = fault ? fault : child(params, CFSTR("param"));
	CFTypeRef value = readValue(child(wrapped, CFSTR("value")), document, codec, 0);
	if (!value)
		return NULL;

	CFDictionaryRef result = NULL;
	if (!fault) {
		const void* key = kWSMethodInvocationResult;
		result = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	} else if (CFGetTypeID(value) == CFDictionaryGetTypeID()) {
		const void* keys[] = { kWSFaultCode, kWSFaultString };
		const void* values[] = { CFDictionaryGetValue(value, CFSTR("faultCode")),
			CFDictionaryGetValue(value, CFSTR("faultString")) };
		if (values[0] && values[1] && CFGetTypeID(values[0]) == CFNumberGetTypeID() &&
			CFGetTypeID(values[1]) == CFStringGetTypeID())
			result = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	CFRelease(value);
	return result;
}

static CFDictionaryRef readRequest(CFXMLTreeRef root, CFXMLTreeRef document, const WSCodec* codec)
{
	CFStringRef method = copyText(child(root, CFSTR("methodName")));
	CFMutableDictionaryRef values = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableArrayRef order = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	CFDictionaryRef result = NULL;
	if (!method || !values || !order)
		goto done;
	CFXMLTreeRef params = child(root, CFSTR("params"));
	for (CFXMLTreeRef item = params ? CFTreeGetFirstChild(params) : NULL; item; item = CFTreeGetNextSibling(item)) {
		CFStringRef tag = elementName(item);
		if (!tag)
			continue;
		CFTypeRef value = CFEqual(tag, CFSTR("param")) ? readValue(child(item, CFSTR("value")), document, codec, 0) : NULL;
		if (!value)
			goto done;
		// XML-RPC arguments are positional; 10.14.4 names them anon0, anon1, ...
		CFStringRef name = CFStringCreateWithFormat(NULL, NULL, CFSTR("anon%ld"), (long) CFArrayGetCount(order));
		CFDictionarySetValue(values, name, value);
		CFArrayAppendValue(order, name);
		CFRelease(name);
		CFRelease(value);
	}
	SInt32 utf8 = kCFStringEncodingUTF8;
	CFNumberRef encoding = CFNumberCreate(NULL, kCFNumberSInt32Type, &utf8);
	if (!encoding)
		goto done;
	const void* keys[] = { kWSMethodName, kWSMethodParameters, kWSMethodParameterOrder, CFSTR("/WSTextEncoding") };
	const void* objects[] = { method, values, order, encoding };
	result = CFDictionaryCreate(NULL, keys, objects, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(encoding);
done:
	if (method) CFRelease(method);
	if (values) CFRelease(values);
	if (order) CFRelease(order);
	return result;
}

CFDictionaryRef WSXMLRPCParse(CFDataRef data, Boolean reply, const WSCodec* codec)
{
	if (!data || CFGetTypeID(data) != CFDataGetTypeID())
		return NULL;
	CFXMLTreeRef document = CFXMLTreeCreateFromData(NULL, data, NULL, kCFXMLParserSkipMetaData, kCFXMLNodeCurrentVersion);
	if (!document)
		return NULL;
	CFXMLTreeRef root = child(document, reply ? CFSTR("methodResponse") : CFSTR("methodCall"));
	CFDictionaryRef result = !root ? NULL : reply ? readReply(root, document, codec) : readRequest(root, document, codec);
	CFRelease(document);
	return result;
}
