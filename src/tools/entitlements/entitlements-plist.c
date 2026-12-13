/* SPDX-License-Identifier: GPL-3.0-only */
#include "entitlements-plist.h"

#include <math.h>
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

static int convert(CFTypeRef plist, enum ent_number_policy number_policy, unsigned depth, struct ent_value* out, const char** error);

static int convert_array(CFArrayRef array, enum ent_number_policy number_policy, unsigned depth, struct ent_value* out, const char** error) {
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
		if (convert(CFArrayGetValueAtIndex(array, i), number_policy, depth + 1, &out->elements[i], error)) {
			return -1;
		}
	}
	return 0;
}

static int convert_dictionary(CFDictionaryRef dictionary, enum ent_number_policy number_policy, unsigned depth, struct ent_value* out, const char** error) {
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
		if (!out->members[i].key || convert(values[i], number_policy, depth + 1, &out->members[i].value, error)) {
			goto done;
		}
	}
	result = 0;

done:
	free(keys);
	free(values);
	return result;
}

static int convert(CFTypeRef plist, enum ent_number_policy number_policy, unsigned depth, struct ent_value* out, const char** error) {
	CFTypeID type = CFGetTypeID(plist);

	if (type == CFBooleanGetTypeID()) {
		out->kind = ENT_BOOL;
		out->boolean = CFBooleanGetValue(plist);
		return 0;
	}
	if (type == CFNumberGetTypeID()) {
		out->kind = ENT_INT;
		if (CFNumberIsFloatType(plist)) {
			if (number_policy == ENT_NUMBERS_INTEGERS_ONLY) {
				*error = "a real value cannot be encoded";
				return -1;
			}
			double real;
			if (!CFNumberGetValue(plist, kCFNumberDoubleType, &real)) {
				*error = "a real value cannot be converted to double";
				return -1;
			}
			// QUIRK: derq coerces reals to integers and clamps finite overflow.
			// macOS 26.7.3 Intel returns INT64_MIN for nonfinite values in the
			// derq probe. macOS 27.0.1 arm64 returns zero for NaN and clamps infinity.
#if defined(__i386__) || defined(__x86_64__)
			// The direct serializer also uses the Intel floating-point conversion's
			// overflow result for finite positive values outside the signed range.
			if (!isfinite(real) ||
			    (number_policy == ENT_NUMBERS_CORE_ENTITLEMENTS && real >= 0x1p63)) {
				out->integer = INT64_MIN;
				return 0;
			}
#endif
			if (isnan(real))
				out->integer = 0;
			else if (real >= 0x1p63)
				out->integer = INT64_MAX;
			else if (real <= -0x1p63)
				out->integer = INT64_MIN;
			else
				out->integer = (int64_t)real;
			return 0;
		}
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
	if (type == CFArrayGetTypeID() || type == CFDictionaryGetTypeID()) {
		if (depth >= ENT_MAX_DEPTH) {
			*error = "the property list is nested too deeply";
			return -1;
		}
		return type == CFArrayGetTypeID() ? convert_array(plist, number_policy, depth, out, error)
		                                 : convert_dictionary(plist, number_policy, depth, out, error);
	}
	*error = "only booleans, integers, strings, arrays and dictionaries can be encoded";
	return -1;
}

int ent_value_from_plist(CFPropertyListRef plist, enum ent_number_policy number_policy, struct ent_value* out, const char** error) {
	memset(out, 0, sizeof(*out));
	if (convert(plist, number_policy, 0, out, error)) {
		ent_value_free(out);
		return -1;
	}
	return 0;
}
