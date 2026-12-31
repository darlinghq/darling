// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Shared by the files that implement the operating system calls
#ifndef IIGS_OS_INTERNAL_H
#define IIGS_OS_INTERNAL_H

#include "iigs_file_type.h"
#include "iigs_handlers.h"
#include "iigs_os.h"
#include "iigs_os_host.h"

#include <sys/stat.h>

#define OS_PATH 8192u
#define OS_NAME 255u
#define OS_VOLUMES 64u
#define OS_SCAN_MAX 65536u
#define OS_BLOCK 512u
#define OS_MAX_FILE 0xffffffu
#define OS_FIELDS 12u /* the most fields of a call */

/* GS/OS Reference, appendix E, table E-1 */
enum os_error {
	OS_CALL = 0x01, OS_COUNT = 0x04, OS_NO_DEVICE = 0x10, OS_IO = 0x27, OS_PROTECTED = 0x2b,
	OS_SYNTAX = 0x40, OS_PATH_MISSING = 0x44, OS_VOLUME = 0x45, OS_FILE = 0x46, OS_EXISTS = 0x47, OS_FULL = 0x48,
	OS_FORMAT = 0x4a, OS_STORAGE = 0x4b, OS_RANGE = 0x4d, OS_ACCESS = 0x4e, OS_BUFFER = 0x4f, OS_BUSY = 0x50,
	OS_PARAM = 0x53, OS_MEMORY = 0x54, OS_DUP_VOLUME = 0x57, OS_PATH_PAIR = 0x5b, OS_HAS_FORK = 0x70, OS_ADD_FORK = 0x71,
};

/* The access word, GS/OS Reference, Create */
enum {
	OS_READ = 1,
	OS_WRITE = 2,
	OS_BACKUP = 0x20, /* changed since the last backup */
	OS_RENAME = 0x40,
	OS_DESTROY = 0x80,
};

struct os_volume {
	int fd;
	bool read_only;
	char name[32], device[33];
};

struct iigs_os {
	struct os_volume volumes[OS_VOLUMES];
	unsigned volume_count;
	char *prefix[IIGS_OS_USER_PREFIX + 1];
	char *program;
	uint16_t preferences;
};

/* A file or a folder of the host, or the place where one would be. parent is a descriptor of the folder, which the caller closes. */
struct os_location {
	int parent;
	unsigned volume;
	struct stat stat;
	char leaf[OS_NAME + 1];
	bool exists, root, trailing;
};

struct os_metadata {
	uint16_t access;
	struct iigs_file_type type;
	uint32_t resource_eof;
	time_t created, modified;
	bool resource; /* an extended file; its resource fork may be empty */
};

/* A resource fork: size bytes of a file from base */
struct os_fork {
	int fd;
	uint32_t base, size;
};

struct os_call {
	struct iigs_invocation *inv;
	struct iigs_os *os;
	uint32_t address;   /* of the parameter block */
	bool standard;      /* GS/OS, not ProDOS 16 */
	unsigned operation; /* the number without the class */
	/* The fields from 1, without the parameter count */
	unsigned count, offsets[OS_FIELDS + 1], sizes[OS_FIELDS + 1];
	uint8_t block[96];
	uint32_t written; /* the fields that go back to the guest */
};

/* iigs_os.c: the fields of the parameter block. A field that the block does not have reads as 0 and is not written. */
const uint8_t *os_field(const struct os_call *call, unsigned field);
uint32_t os_arg(const struct os_call *call, unsigned field);
void os_put(struct os_call *call, unsigned field, uint32_t value);
void os_put_bytes(struct os_call *call, unsigned field, const uint8_t *bytes);
/* The processor has 24 address lines: the highest byte of a pointer means nothing, and programs keep marks there. */
static inline uint32_t os_pointer(uint32_t address)
{
	return address & 0x00ffffffu;
}
uint16_t os_string(const struct os_call *call, uint32_t pointer, char result[OS_PATH]);
uint16_t os_result_string(const struct os_call *call, uint32_t pointer, const char *string);
uint16_t os_path_arg(const struct os_call *call, unsigned field, char path[OS_PATH]);
uint16_t os_options(const struct os_call *call, unsigned field);

/* iigs_os_path.c */
uint16_t os_errno(int error);
unsigned os_find_volume(const struct iigs_os *os, const char *name);
unsigned os_find_device(const struct iigs_os *os, const char *name);
bool os_equal(const char *left, const char *right);
/* The name that the guest sees; false if it does not see the file at all. */
bool os_visible(const char *name, char visible[OS_NAME + 1]);
uint16_t os_expand(const struct iigs_os *os, const char *path, unsigned default_prefix,
	bool translate_device, char result[OS_PATH]);
uint16_t os_resolve(const struct iigs_os *os, const char *path, struct os_location *location);
bool os_identity(int fd, const struct stat *identity);
int os_open_subject(const struct os_location *location, int flags);

/* iigs_os_metadata.c */
bool os_sidecar_name(const char *name, char companion[OS_NAME + 1]);
uint16_t os_metadata_read(const struct os_location *location, struct os_metadata *metadata, struct os_fork *fork);
/* fork is NULL if the resource fork stays as it is. */
uint16_t os_metadata_write(const struct os_location *location, const struct os_metadata *metadata, const struct os_fork *fork);

/* iigs_os_files.c: the calls that take the pathname of a file */
uint16_t os_named_file(struct os_call *call);

#endif
