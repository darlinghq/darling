// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The ProDOS type of a file of the host. The code calls nothing and keeps nothing, so that everything that has to agree on the type
// of a file can contain it: the Apple IIgs support, and LaunchServices.
#ifndef IIGS_FILE_TYPE_H
#define IIGS_FILE_TYPE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
	IIGS_TYPE_TXT = 0x04,
	IIGS_TYPE_DIRECTORY = 0x0f,
	IIGS_TYPE_S16 = 0xb3, /* a program */
	IIGS_TYPE_SYS = 0xff,
};

struct iigs_file_type {
	uint16_t type;
	uint32_t aux;
};

/* What a type was taken from. */
enum iigs_type_source {
	IIGS_TYPE_UNKNOWN, /* type $00 */
	IIGS_TYPE_GUESS,   /* the ending .txt */
	IIGS_TYPE_FINDER,
	IIGS_TYPE_NAME,
	IIGS_TYPE_PRODOS,
};

#define IIGS_FINDER_TYPE_SIZE 8u /* the type and the creator, at the start of com.apple.FinderInfo */
#define IIGS_PRODOS_INFO_SIZE 8u /* the entry 11 of an AppleDouble file: access, type, auxiliary type */

/* The type of a file that is not a folder. In this order: the ProDOS entry of its AppleDouble file, the end ",ttaaaa" of its name,
 * its Finder information. A source that the file does not have is NULL.
 */
enum iigs_type_source iigs_file_type(const char *name, const uint8_t *prodos, const uint8_t *finder, struct iigs_file_type *type);

/* The length of a name without the end ",ttaaaa", in hexadecimal digits, that some programs give files for their type; 0 if it has
 * none. type may be NULL.
 */
size_t iigs_file_type_suffix(const char *name, struct iigs_file_type *type);

/* False if the Finder information has neither a type nor a creator, and so says nothing. */
bool iigs_file_type_from_finder(const uint8_t *finder, struct iigs_file_type *type);
/* Finder information that iigs_file_type_from_finder reads back as the same type. False if there is none. */
bool iigs_file_type_to_finder(const struct iigs_file_type *type, uint8_t finder[IIGS_FINDER_TYPE_SIZE]);

enum { IIGS_LOAD_HEADER_SIZE = 44 };
/* Whether a file of this size that begins with these bytes looks like a load file: the header of its first segment. */
bool iigs_file_is_load(const uint8_t header[IIGS_LOAD_HEADER_SIZE], uint64_t size);

#endif
