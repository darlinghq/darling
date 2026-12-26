// SPDX-License-Identifier: GPL-3.0-only
// Strict parser for a bootstrap lookup request and builders for its replies. Layout observed from the bytes a public-API client
// sends (tests/mldr/macos/probes/mach/capture.c), see PROVENANCE.md "Mach layer M0". Pure bytes: no Mach calls.
#ifndef XPC_LOOKUP_H
#define XPC_LOOKUP_H
#include <stddef.h>

enum { XL_LOOKUP_ID = 0x400000cf, XL_REPLY_ID = 0x20000000 };
enum { XL_NAME_MAX = 4096 }; // our own cap on the service name length, not an observed limit
enum xl_status {
	XL_OK = 0, XL_SHORT, XL_NOT_COMPLEX, XL_DESCRIPTORS, XL_DICT_TRUNCATED, XL_DICT_HEADER, XL_DICT_LENGTH,
	XL_KEY, XL_TAG, XL_STRING, XL_NAME_TOO_LONG, XL_NAME_NUL, XL_NO_NAME
};

// On XL_OK, *name points into msg at a NUL-terminated string of exactly *len bytes (no embedded NUL).
enum xl_status xl_parse_lookup(const void *msg, unsigned size, const char **name, unsigned *len);

// Builds a complete reply message into buf (cap bytes); returns its size, or 0 if it does not fit. reply_port is the
// request's reply port (sent as a send-once right back), svc the port handed out with a copy-send right.
unsigned xl_reply_ok(void *buf, size_t cap, unsigned reply_port, unsigned svc, long pid);
unsigned xl_reply_error(void *buf, size_t cap, unsigned reply_port, long error, long pid);
#endif
