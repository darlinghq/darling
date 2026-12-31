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

#include <dirent.h>
#include <sys/stat.h>

#define OS_PATH 8192u
#define OS_NAME 255u
#define OS_VOLUMES 64u
#define OS_SCAN_MAX 65536u
#define OS_BLOCK 512u
#define OS_MAX_FILE 0xffffffu
#define OS_FILES 255u
#define OS_NOTIFY 64u
#define OS_PRODOS 1u /* the number of the file system */
#define OS_FIELDS 17u /* the most fields of a call */

/* GS/OS Reference, appendix E, table E-1 */
enum os_error {
	OS_COUNT = 0x04, OS_ACTIVE = 0x07, OS_NO_DEVICE = 0x10, OS_DEVICE = 0x11, OS_REQUEST = 0x20, OS_CODE = 0x21, OS_BAD_CALL = 0x22,
	OS_IRQ_FULL = 0x25, OS_IO = 0x27, OS_DISCONNECTED = 0x28, OS_PROTECTED = 0x2b, OS_SYNTAX = 0x40, OS_REF = 0x43, OS_PATH_MISSING = 0x44, OS_VOLUME = 0x45, OS_FILE = 0x46, OS_EXISTS = 0x47, OS_FULL = 0x48,
	OS_FORMAT = 0x4a, OS_STORAGE = 0x4b, OS_EOF = 0x4c, OS_RANGE = 0x4d, OS_ACCESS = 0x4e, OS_BUFFER = 0x4f, OS_BUSY = 0x50,
	OS_PARAM = 0x53, OS_MEMORY = 0x54, OS_DUP_VOLUME = 0x57, OS_LEVEL = 0x59, OS_PATH_PAIR = 0x5b, OS_UNSUPPORTED = 0x5d,
	OS_UNAVAILABLE = 0x60, OS_END_DIR = 0x61, OS_NO_FORK = 0x63, OS_FST = 0x64, OS_DEVICE_NAME = 0x67, OS_HAS_FORK = 0x70, OS_ADD_FORK = 0x71,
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

/* What gets a new date when a file changes (GS/OS Reference, chapter 12, SetTimeStamp) */
enum { OS_STAMP_FILE, OS_STAMP_PARENT, OS_STAMP_ALL };

/* An open file. Its reference number is its place in iigs_os.files, from 1. */
struct os_file {
	char *path; /* as the guest has it; NULL if the number is free */
	int parent; /* the folder that it is in */
	char leaf[OS_NAME + 1];
	struct stat identity;
	int fd;              /* the data, the folder, or a file with the resource fork */
	uint32_t base, size; /* of the resource fork in it */
	uint32_t mark;
	time_t changed;
	DIR *entries;
	uint32_t entries_read, entry; /* how many of the folder's entries are read, and the one that the guest had last */
	uint16_t access, volume, standard; /* standard: opened as prefix 10, 11 or 12 */
	uint8_t level, mask;
	bool directory, resource, owned, dirty, exclusive, deny_write, internal_level, newline;
	bool terminators[256];
};

/* The routines of the guest that AddNotifyProc has registered, and the event that they are told of */
struct os_notify {
	uint32_t queue[OS_NOTIFY], event;
	unsigned count, next;
	uint16_t device, error;
	enum iigs_dispatch_stop stop;
	bool running;
};

struct iigs_os {
	struct os_volume volumes[OS_VOLUMES];
	struct os_file files[OS_FILES];
	struct os_notify notify;
	struct iigs_os_quit quit;
	char *prefix[IIGS_OS_USER_PREFIX + 1];
	char *program, *first_program, *quit_path, **quit_stack;
	size_t quit_depth;
	unsigned volume_count, stamp;
	uint16_t preferences, shutdown_flags, last_device;
	uint16_t standard[3]; /* the reference numbers of the last files opened as prefix 10, 11 and 12 */
	uint8_t level;
	bool internal_level, session, uppercase;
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
	uint16_t changed_volume; /* the volume that the call has written to, or 0 */
	enum iigs_dispatch_stop stop;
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
/* GetDirEntry returns as much of a string as there is room for, also with OS_BUFFER. */
uint16_t os_entry_string(const struct os_call *call, uint32_t pointer, const char *string);
uint16_t os_path_arg(const struct os_call *call, unsigned field, char path[OS_PATH]);
uint16_t os_options(const struct os_call *call, unsigned field);

/* iigs_os_path.c */
/* The length of the character of UTF-8 at from, which has size bytes, at least one; 0 if there is none */
size_t os_utf8(const uint8_t *from, size_t size, uint32_t *code);
uint16_t os_errno(int error);
unsigned os_find_volume(const struct iigs_os *os, const char *name);
unsigned os_find_device(const struct iigs_os *os, const char *name);
bool os_equal(const char *left, const char *right);
void os_uppercase(char *name);
/* The name that the guest sees; false if it does not see the file at all. */
bool os_visible(const char *name, char visible[OS_NAME + 1]);
uint16_t os_expand(const struct iigs_os *os, const char *path, unsigned default_prefix,
	bool translate_device, char result[OS_PATH]);
/* The number of the prefix if the path is nothing else, or a number that none has */
unsigned os_prefix_only(const char *path);
uint16_t os_resolve(const struct iigs_os *os, const char *path, struct os_location *location);
bool os_identity(int fd, const struct stat *identity);
int os_open_subject(const struct os_location *location, int flags);

/* iigs_os_metadata.c */
uint16_t os_copy(int to, uint64_t to_base, int from, uint64_t from_base, uint32_t size);
bool os_sidecar_name(const char *name, char companion[OS_NAME + 1]);
uint16_t os_metadata_read(const struct os_location *location, struct os_metadata *metadata, struct os_fork *fork);
/* fork is NULL if the resource fork stays as it is. */
uint16_t os_metadata_write(const struct os_location *location, const struct os_metadata *metadata, const struct os_fork *fork);

/* iigs_os_files.c: the calls that take the pathname of a file */
uint16_t os_named_file(struct os_call *call);
uint32_t os_size(off_t size);
uint32_t os_blocks(uint32_t size);
unsigned os_storage(const struct stat *stat, const struct os_metadata *metadata);
void os_dates(struct os_call *call, unsigned field, time_t value, bool packed);
bool os_same_object(const struct stat *a, const struct stat *b);
bool os_subject_current(int parent, const char *leaf, const struct stat *identity);
void os_stamp_parents(const struct iigs_os *os, const char *path);

/* iigs_os_open.c */
uint16_t os_open_file(struct os_call *call);
uint16_t os_directory_entry(struct os_call *call);
uint16_t os_reference(struct os_call *call);
uint16_t os_session(struct os_call *call);
/* For the Resource Manager: an open resource fork by its reference number, or NULL */
struct os_file *os_open_fork(struct iigs_os *os, uint16_t number);
/* Put a file of our own with size bytes in the place of the fork's contents and give it to the host. It keeps fd, unless there is an
 * error; then everything is as before. */
uint16_t os_replace_fork(const struct iigs_os *os, struct os_file *file, int fd, uint32_t size);
bool os_is_open(const struct iigs_os *os, const struct stat *identity);
void os_close_all(struct iigs_os *os);

/* iigs_os_device.c */
uint16_t os_device(struct os_call *call);

/* iigs_os_control.c */
uint16_t os_notify(struct os_call *call);
uint16_t os_end(struct os_call *call);
/* The call is done, except that routines of the guest may have to hear of it. */
uint16_t os_finish(struct os_call *call, uint16_t error);

#endif
