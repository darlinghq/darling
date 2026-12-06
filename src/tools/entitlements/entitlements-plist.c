/* SPDX-License-Identifier: GPL-3.0-only */
#include "entitlements-plist.h"

#include <stdlib.h>
#include <string.h>

static char* copy_utf8(CFStringRef string, const char** error) {
	CFIndex size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1;
	char* copy = malloc((size_t)size);
	CFIndex used = 0;

	if (!copy) {
		*error = "out of memory";
		return NULL;
	}
	if (CFStringGetBytes(string, CFRangeMake(0, CFStringGetLength(string)), kCFStringEncodingUTF8, 0, false, (UInt8*)copy, size - 1, &used) !=
	    CFStringGetLength(string)) {
		free(copy);
		*error = "a string cannot be converted to UTF-8";
		return NULL;
	}
	copy[used] = '\0';
	/* the encoder takes C strings: a string with a NUL in it would be cut short */
	if (memchr(copy, 0, (size_t)used) != NULL) {
		free(copy);
		*error = "a string contains a NUL character";
		return NULL;
	}
	return copy;
}

static int convert(CFTypeRef plist, struct ent_value* out, const char** error);

static int convert_array(CFArrayRef array, struct ent_value* out, const char** error) {
	CFIndex count = CFArrayGetCount(array);

	/* zeroed, so that a failure part way through can be released */
	out->kind = ENT_ARRAY;
	out->elements = calloc((size_t)count ? (size_t)count : 1, sizeof(*out->elements));
	if (!out->elements) {
		*error = "out of memory";
		return -1;
	}
	out->count = (size_t)count;
	for (CFIndex i = 0; i < count; ++i) {
		if (convert(CFArrayGetValueAtIndex(array, i), &out->elements[i], error)) {
			return -1;
		}
	}
	return 0;
}

static int convert_dictionary(CFDictionaryRef dictionary, struct ent_value* out, const char** error) {
	CFIndex count = CFDictionaryGetCount(dictionary);
	const void** keys = malloc(((size_t)count ? (size_t)count : 1) * sizeof(*keys));
	const void** values = malloc(((size_t)count ? (size_t)count : 1) * sizeof(*values));
	int result = -1;

	out->kind = ENT_DICT;
	out->members = calloc((size_t)count ? (size_t)count : 1, sizeof(*out->members));
	if (!keys || !values || !out->members) {
		*error = "out of memory";
		goto done;
	}
	out->count = (size_t)count;
	CFDictionaryGetKeysAndValues(dictionary, keys, values);

	for (CFIndex i = 0; i < count; ++i) {
		if (CFGetTypeID(keys[i]) != CFStringGetTypeID()) {
			*error = "a dictionary key is not a string";
			goto done;
		}
		out->members[i].key = copy_utf8(keys[i], error);
		if (!out->members[i].key || convert(values[i], &out->members[i].value, error)) {
			goto done;
		}
	}
	result = 0;

done:
	free(keys);
	free(values);
	return result;
}

static int convert(CFTypeRef plist, struct ent_value* out, const char** error) {
	CFTypeID type = CFGetTypeID(plist);

	if (type == CFBooleanGetTypeID()) {
		out->kind = ENT_BOOL;
		out->boolean = CFBooleanGetValue(plist);
		return 0;
	}
	if (type == CFNumberGetTypeID()) {
		if (CFNumberIsFloatType(plist)) {
			*error = "a real value cannot be encoded";
			return -1;
		}
		out->kind = ENT_INT;
		if (!CFNumberGetValue(plist, kCFNumberSInt64Type, &out->integer)) {
			*error = "an integer is outside the 64-bit range";
			return -1;
		}
		/* CFNumberGetValue only looks at the low 64 bits of a wider integer: a positive one above INT64_MAX comes out negative */
		if (out->integer < 0) {
			SInt64 zero = 0;
			CFNumberRef zero_number = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &zero);
			if (!zero_number) {
				*error = "out of memory";
				return -1;
			}
			CFComparisonResult order = CFNumberCompare(plist, zero_number, NULL);

			CFRelease(zero_number);
			if (order == kCFCompareGreaterThan) {
				*error = "an integer is outside the 64-bit range";
				return -1;
			}
		}
		return 0;
	}
	if (type == CFStringGetTypeID()) {
		out->kind = ENT_STRING;
		out->string = copy_utf8(plist, error);
		return out->string ? 0 : -1;
	}
	if (type == CFArrayGetTypeID()) {
		return convert_array(plist, out, error);
	}
	if (type == CFDictionaryGetTypeID()) {
		return convert_dictionary(plist, out, error);
	}
	*error = "only booleans, integers, strings, arrays and dictionaries can be encoded";
	return -1;
}

void ent_value_free(struct ent_value* value) {
	switch (value->kind) {
		case ENT_STRING:
			free((void*)value->string);
			break;
		case ENT_ARRAY:
			for (size_t i = 0; i < value->count; ++i) {
				ent_value_free(&value->elements[i]);
			}
			free(value->elements);
			break;
		case ENT_DICT:
			for (size_t i = 0; i < value->count; ++i) {
				free((void*)value->members[i].key);
				ent_value_free(&value->members[i].value);
			}
			free(value->members);
			break;
		default:
			break;
	}
	value->kind = ENT_BOOL;
}

int ent_value_from_plist(CFPropertyListRef plist, struct ent_value* out, const char** error) {
	memset(out, 0, sizeof(*out));
	if (convert(plist, out, error)) {
		ent_value_free(out);
		return -1;
	}
	return 0;
}
