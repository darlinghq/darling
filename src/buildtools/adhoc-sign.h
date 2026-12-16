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

/*
 * The signing code of adhoc-sign.c, for another program that is built with it. That file is compiled
 * with ADHOC_SIGN_LIBRARY defined to leave out its command line. SHA-256 comes from OpenSSL on a
 * Linux host and from CommonCrypto on Darwin, so the layout of the signature is written once.
 */

#ifndef ADHOC_SIGN_H
#define ADHOC_SIGN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

struct adhoc_buffer {
	uint8_t* data;
	size_t length;
};

/* Blobs that are bound into the signature besides the code; each is optional. */
struct adhoc_slots {
	const uint8_t* entitlements;           /* the XML entitlements plist, as it is in the file */
	size_t entitlements_length;
	const uint8_t* der_entitlements;       /* the DER form of the same entitlements */
	size_t der_entitlements_length;
	const uint8_t* info_plist_hash;        /* SHA-256 of the bundle's Info.plist: 32 bytes */
	const uint8_t* resources_hash;         /* SHA-256 of the bundle's CodeResources file: 32 bytes */
};

/* the name that the messages start with */
extern const char* adhoc_progname;

bool adhoc_sha256(const void* data, size_t length, uint8_t out[32]);

/*
 * Signs the Mach-O image, or every image of a universal file, in @p in. Returns 0 with the signed file in
 * @p out (to be released with free), 1 if @p in holds nothing to sign (a script, an object file, ...) and -1
 * after printing a message. @p slots may be NULL.
 */
int adhoc_sign_buffer(const char* name, const uint8_t* in, size_t length, const char* identifier, const struct adhoc_slots* slots, struct adhoc_buffer* out);

/* @p path in full, with its attributes; -1 after printing a message */
int adhoc_read_file(const char* path, struct adhoc_buffer* buffer, struct stat* st);

/* replaces @p path atomically, keeping permissions and optionally Darwin extended attributes */
int adhoc_write_file(const char* path, const struct adhoc_buffer* buffer, const struct stat* st, bool preserve_xattrs);

/* whether @p data looks like an XML property list: what an entitlements file has to be */
bool adhoc_looks_like_xml_plist(const uint8_t* data, size_t length);

#endif
