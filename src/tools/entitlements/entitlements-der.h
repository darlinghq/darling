/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DARLING_TOOLS_ENTITLEMENTS_DER_H
#define DARLING_TOOLS_ENTITLEMENTS_DER_H

/*
 * The DER form of an entitlements dictionary, as embedded in a code signature and written by
 * `derq query --raw`.
 *
 * The encoding is ASN.1 DER:
 *   - the whole value is APPLICATION 16 (tag 0x70), holding the INTEGER 1 (the format version) and the
 *     dictionary;
 *   - a dictionary is CONTEXT 16 (tag 0xb0), holding one SEQUENCE per entry: a UTF8String key and the
 *     value. Entries are sorted by key, comparing the UTF-8 bytes;
 *   - an array is a SEQUENCE, a string a UTF8String, a boolean a BOOLEAN (0xff for true) and an
 *     integer an INTEGER with the shortest two's complement form.
 * Dates and data values have no encoding. Dictionary keys must be nonempty.
 *
 * The tree below is a plain description of a property list, so the encoder can be tested without
 * CoreFoundation; entitlements-plist.c builds it from a CFPropertyList.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum ent_kind {
	ENT_BOOL,
	ENT_INT,
	ENT_STRING,
	ENT_ARRAY,
	ENT_DICT,
};

struct ent_member;

struct ent_value {
	enum ent_kind kind;
	bool boolean;                 /* ENT_BOOL */
	int64_t integer;              /* ENT_INT */
	const char* string;           /* ENT_STRING: UTF-8, NUL-terminated */
	struct ent_value* elements;   /* ENT_ARRAY: count values */
	struct ent_member* members;   /* ENT_DICT: count entries, in any order */
	size_t count;
};

struct ent_member {
	const char* key;              /* UTF-8, NUL-terminated */
	struct ent_value value;
};

/* the deepest nesting of arrays and dictionaries that is encoded; entitlements are 2 or 3 deep */
#define ENT_MAX_DEPTH 32

/*
 * Encodes @p root, which has to be a dictionary, into a new malloc'ed buffer. Returns 0 on success.
 * On failure it returns -1 and sets *@p error to a static message (the root is not a dictionary, a
 * duplicate or empty key, a tree that is too deep, or out of memory).
 */
int ent_der_encode(const struct ent_value* root, uint8_t** der, size_t* der_length, const char** error);

#endif
