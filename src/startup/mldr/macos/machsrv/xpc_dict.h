// SPDX-License-Identifier: GPL-3.0-only
// Bounded reader for the XPC-format dictionary of a bootstrap request (layout observed, PROVENANCE.md "Mach layer M1"); pure bytes.
// Every offset is checked in 64 bits against the message size before any byte is read.
#ifndef XPC_DICT_H
#define XPC_DICT_H
#include <stddef.h>

enum { XD_MAGIC = 0x40585043, XD_VERSION = 5, XD_T_DICT = 0xf000 };
enum { XD_MAX_DESC = 4, XD_MAX_KEYS = 64 }; // our own caps, not observed limits
enum xd_tag { XD_I64 = 0x3000, XD_U64 = 0x4000, XD_STR = 0x9000, XD_UUID = 0xa000, XD_SEND = 0xd000 };
enum xd_status {
	XD_OK = 0, XD_SHORT, XD_NOT_COMPLEX, XD_DESCRIPTORS, XD_DICT_TRUNCATED, XD_DICT_HEADER, XD_DICT_LENGTH,
	XD_KEY, XD_TAG, XD_STRING, XD_END, XD_COUNT
};

struct xd {
	const unsigned char *b;
	unsigned long long off, end;
	unsigned left;
	unsigned ndesc; // port descriptors before the dictionary
};
struct xd_item {
	const char *key;
	unsigned tag;
	unsigned long long num; // XD_U64, XD_I64 (two's complement)
	const char *str;        // XD_STR: NUL-terminated inside the message, slen bytes before the NUL
	unsigned slen;
};

// Validates the message frame and positions the iterator on the first entry. XD_OK or the reason it was refused.
enum xd_status xd_open(struct xd *, const void *msg, unsigned size);
// XD_OK with *it filled, XD_END after the last entry, or the reason the next entry is malformed.
enum xd_status xd_next(struct xd *, struct xd_item *it);
#endif
