// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_os_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct iigs_os *iigs_os_create(void)
{
	struct iigs_os *os = calloc(1, sizeof(*os));
	if (!os)
		return NULL;
	os->stamp = OS_STAMP_ALL;
	/* GS/OS Reference, table 2-5 */
	for (unsigned i = 10; i <= 12; ++i) {
		os->prefix[i] = strdup(".CONSOLE");
		if (!os->prefix[i]) {
			iigs_os_destroy(os);
			return NULL;
		}
	}
	return os;
}

void iigs_os_destroy(struct iigs_os *os)
{
	if (!os)
		return;
	os_close_all(os);
	for (unsigned i = 0; i < os->volume_count; ++i)
		close(os->volumes[i].fd);
	for (unsigned i = 0; i <= IIGS_OS_USER_PREFIX; ++i)
		free(os->prefix[i]);
	while (os->quit_depth)
		free(os->quit_stack[--os->quit_depth]);
	free(os->quit_stack);
	free(os->quit_path);
	free(os->first_program);
	free(os->program);
	free(os);
}

uint16_t iigs_os_register_volume(struct iigs_os *os, const char *name, const char *folder,
	bool read_only)
{
	if (!os || !folder || !name || !*name || strnlen(name, 32) == 32 ||
		strpbrk(name, ":/") || strcmp(name, ".") == 0 || strcmp(name, "..") == 0 ||
		strncmp(name, "._", 2) == 0)
		return OS_SYNTAX;
	if (os_find_volume(os, name))
		return OS_DUP_VOLUME;
	if (os->volume_count == OS_VOLUMES)
		return OS_MEMORY;
	int fd = open(folder, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
		return os_errno(errno);
	struct os_volume *volume = &os->volumes[os->volume_count++];
	volume->fd = fd;
	volume->read_only = read_only;
	strcpy(volume->name, name);
	/* GUESS: exported folders get synthetic device names, starting with .D1. */
	(void)snprintf(volume->device, sizeof(volume->device), ".D%u", os->volume_count);
	if (os->volume_count == 1) {
		/* GS/OS Reference, Table 2-5, boot defaults. */
		char boot[34];
		(void)snprintf(boot, sizeof(boot), ":%s:", name);
		uint16_t error = iigs_os_set_prefix(os, 0, boot);
		if (!error)
			error = iigs_os_set_prefix(os, 2, "*:SYSTEM:LIBS");
		if (error) {
			free(os->prefix[0]);
			os->prefix[0] = NULL;
			--os->volume_count;
			close(fd);
			return error;
		}
	}
	return 0;
}

uint16_t iigs_os_set_prefix(struct iigs_os *os, unsigned number, const char *path)
{
	if (!os || !path || number > IIGS_OS_USER_PREFIX)
		return OS_SYNTAX;
	char expanded[OS_PATH];
	uint16_t error = *path ? os_expand(os, path, number, false, expanded) : 0;
	char *copy = NULL;
	if (!error && *path) {
		size_t length = strlen(expanded);
		if (expanded[0] == ':' && expanded[length - 1] != ':') {
			if (length + 1 == OS_PATH)
				error = OS_SYNTAX;
			else {
				expanded[length++] = ':';
				expanded[length] = 0;
			}
		}
		if (number >= 1 && number <= 7 && length > 64)
			error = OS_SYNTAX;
		if (!error && !(copy = strdup(expanded)))
			return OS_MEMORY;
	}
	free(os->prefix[number]);
	os->prefix[number] = copy;
	return error;
}

int iigs_os_open_path(const struct iigs_os *os, const char *path)
{
	char expanded[OS_PATH];
	struct os_location location;
	if (!os || !path || os_expand(os, path, 0, true, expanded) || os_resolve(os, expanded, &location))
		return -1;
	int fd = location.exists ? os_open_subject(&location, O_RDONLY) : -1;
	close(location.parent);
	return fd;
}

uint16_t iigs_os_set_program(struct iigs_os *os, const char *path)
{
	if (!os || !path)
		return OS_PARAM;
	char expanded[OS_PATH];
	uint16_t error = os_expand(os, path, 0, true, expanded);
	if (error)
		return error;
	char *last = strrchr(expanded, ':');
	if (expanded[0] != ':' || last == expanded || !last[1])
		return OS_SYNTAX;
	char *program = strdup(expanded), *first = os->first_program ? NULL : strdup(expanded);
	last[1] = 0;
	/* GS/OS Reference, tables 2-5 and 2-6: the folder of the program. Prefix 1 stays empty if it is too long for ProDOS 16. */
	bool is_short = strlen(expanded) <= 64;
	char *folder[] = {is_short ? strdup(expanded) : NULL, strdup(expanded), strdup(expanded)};
	static const unsigned numbers[] = {1, 9, IIGS_OS_USER_PREFIX};
	if (!program || (!first && !os->first_program) || (is_short && !folder[0]) || !folder[1] || !folder[2]) {
		free(program);
		free(first);
		for (unsigned i = 0; i < 3; ++i)
			free(folder[i]);
		return OS_MEMORY;
	}
	for (unsigned i = 13; i < 32; ++i) {
		free(os->prefix[i]);
		os->prefix[i] = NULL;
	}
	for (unsigned i = 0; i < 3; ++i) {
		free(os->prefix[numbers[i]]);
		os->prefix[numbers[i]] = folder[i];
	}
	if (first)
		os->first_program = first;
	os->notify.running = false;
	free(os->program);
	os->program = program;
	return 0;
}

const uint8_t *os_field(const struct os_call *call, unsigned field)
{
	return field && field <= call->count ? call->block + call->offsets[field] : NULL;
}

uint32_t os_arg(const struct os_call *call, unsigned field)
{
	const uint8_t *bytes = os_field(call, field);
	return bytes && call->sizes[field] <= 4 ? iigs_read(bytes, call->sizes[field]) : 0;
}

void os_put(struct os_call *call, unsigned field, uint32_t value)
{
	if (field <= call->count && field && call->sizes[field] <= 4) {
		iigs_write(call->block + call->offsets[field], call->sizes[field], value);
		call->written |= 1u << field;
	}
}

void os_put_bytes(struct os_call *call, unsigned field, const uint8_t *bytes)
{
	if (field <= call->count && field) {
		memcpy(call->block + call->offsets[field], bytes, call->sizes[field]);
		call->written |= 1u << field;
	}
}

/* GS/OS Reference, Making GS/OS Calls, String Format. */
uint16_t os_string(const struct os_call *call, uint32_t pointer, char result[OS_PATH])
{
	pointer = os_pointer(pointer);
	uint8_t header[2];
	unsigned width = call->standard ? 2u : 1u;
	struct iigs_memory *memory = call->inv->memory;
	if (!pointer || !iigs_guest_read(memory, pointer, header, width))
		return OS_PARAM;
	uint32_t length = iigs_read(header, width);
	if (length >= OS_PATH)
		return OS_SYNTAX;
	if (length && !iigs_guest_read(memory, pointer + width, result, length))
		return OS_PARAM;
	if (memchr(result, 0, length))
		return OS_SYNTAX;
	result[length] = 0;
	return 0;
}

/* The size of the buffer, the length of the string, the string. A string that does not fit leaves its length, and with partial also what
 * there is room for (GS/OS Reference, chapter 3, GS/OS result buffer).
 */
static uint16_t result_buffer(struct iigs_memory *memory, uint32_t pointer, const char *string, bool partial)
{
	uint8_t header[2];
	uint32_t length = (uint32_t)strlen(string);
	if (!pointer || !iigs_guest_read(memory, pointer, header, 2))
		return OS_PARAM;
	uint32_t capacity = iigs_read(header, 2);
	if (capacity < 4)
		return OS_BUFFER;
	if (!iigs_guest_range(memory, pointer, capacity, true))
		return OS_PARAM;
	bool fits = capacity - 4 >= length;
	iigs_write(header, 2, length);
	iigs_guest_write(memory, pointer + 2, header, 2);
	if (fits || partial)
		iigs_guest_write(memory, pointer + 4, string, fits ? length : capacity - 4);
	return fits ? 0 : OS_BUFFER;
}

uint16_t os_result_string(const struct os_call *call, uint32_t pointer, const char *string)
{
	struct iigs_memory *memory = call->inv->memory;
	pointer = os_pointer(pointer);
	if (call->standard)
		return result_buffer(memory, pointer, string, false);
	uint32_t length = (uint32_t)strlen(string);
	uint8_t header = (uint8_t)length;
	if (length > UINT8_MAX)
		return OS_BUFFER;
	return pointer && iigs_guest_range(memory, pointer, length + 1, true) && iigs_guest_write(memory, pointer, &header, 1) &&
		(!length || iigs_guest_write(memory, pointer + 1, string, length)) ? 0 : OS_PARAM;
}

uint16_t os_entry_string(const struct os_call *call, uint32_t pointer, const char *string)
{
	/* In the ProDOS 16 call too it is a buffer of GS/OS (GS/OS Technical Note 13). */
	return result_buffer(call->inv->memory, os_pointer(pointer), string, true);
}

uint16_t os_options(const struct os_call *call, unsigned field)
{
	/* GS/OS Reference, chapter 4, Using the optionList parameter: no data, only the number of the file system, ProDOS. */
	uint32_t pointer = os_pointer(os_arg(call, field));
	if (!pointer)
		return 0;
	uint8_t header[4];
	struct iigs_memory *memory = call->inv->memory;
	if (!iigs_guest_read(memory, pointer, header, 2))
		return OS_PARAM;
	uint32_t capacity = iigs_read(header, 2);
	if (capacity < 4 || !iigs_guest_range(memory, pointer, capacity, true))
		return OS_PARAM;
	iigs_write(header, 2, 2);
	iigs_write(header + 2, 2, OS_PRODOS);
	unsigned size = capacity < 6 ? 2u : 4u;
	if (!iigs_guest_write(memory, pointer + 2, header, size))
		return OS_PARAM;
	return capacity < 6 ? OS_BUFFER : 0;
}

uint16_t os_path_arg(const struct os_call *call, unsigned field, char path[OS_PATH])
{
	char input[OS_PATH];
	uint16_t error = os_string(call, os_arg(call, field), input);
	return error ? error : os_expand(call->os, input, 0, true, path);
}

static uint16_t prefix(struct os_call *call)
{
	unsigned number = os_arg(call, 1);
	if (number > (call->standard ? 31u : 7u))
		return call->operation == 9 ? OS_SYNTAX : OS_PARAM;
	if (call->operation == 9) {
		char input[OS_PATH];
		uint16_t error = os_string(call, os_arg(call, 2), input);
		if (!call->standard && !error) {
			if (!strpbrk(input, ":/") && ((input[0] >= '0' && input[0] <= '7') || input[0] == '*') && !input[1])
				strcat(input, "/");
			if (strnlen(input, OS_PATH) > 64)
				error = OS_SYNTAX;
		}
		if (error == OS_SYNTAX)
			(void)iigs_os_set_prefix(call->os, number, "");
		return error ? error : iigs_os_set_prefix(call->os, number, input);
	}
	const char *stored = call->os->prefix[number];
	char output[OS_PATH];
	(void)snprintf(output, sizeof(output), "%s", stored ? stored : "");
	if (!call->standard) {
		for (char *p = output; *p; ++p) {
			if (*p == ':')
				*p = '/';
		}
	}
	return os_result_string(call, os_arg(call, 2), output);
}

static uint16_t expand(struct os_call *call)
{
	char input[OS_PATH], output[OS_PATH];
	uint32_t flags = os_arg(call, 3);
	if (flags & ~0x8000u)
		return OS_PARAM;
	uint16_t error = os_string(call, os_arg(call, 1), input);
	if (!error)
		error = os_expand(call->os, input, 0, true, output);
	if (error)
		return error;
	if (flags)
		os_uppercase(output);
	return os_result_string(call, os_arg(call, 2), output);
}

static uint16_t system_info(struct os_call *call)
{
	struct iigs_os *os = call->os;
	switch (call->operation) {
	case 0x0c:
		os->preferences = (uint16_t)(os_arg(call, 1) & 0xe000u);
		return 0;
	case 0x0f:
		os_put(call, 1, os->preferences);
		return 0;
	case 0x27: {
		const char *name = os->program ? strrchr(os->program, ':') + 1 : "";
		return os_result_string(call, os_arg(call, 1), name);
	}
	case 0x28: {
		if (!os->volume_count)
			return OS_VOLUME;
		char name[34];
		/* GS/OS Reference, GetBootVol, and ProDOS 16 Reference, chapter 12. */
		char sep = call->standard ? ':' : '/';
		(void)snprintf(name, sizeof(name), "%c%s%c", sep, os->volumes[0].name, sep);
		return os_result_string(call, os_arg(call, 1), name);
	}
	case 0x2a:
		os_put(call, 1, IIGS_OS_VERSION);
		return 0;
	default: return 0;
	}
}

struct os_spec {
	uint16_t (*run)(struct os_call *call);
	uint32_t outputs; /* fields that get a result */
	unsigned minimum; /* of the parameter count */
};

#define FIELD(n) (1u << (n))
#define FIELDS(first, last) ((FIELD((last) + 1) - 1) & ~(FIELD(first) - 1))
#define SPECS 0x3au
static const struct os_spec specs[2][SPECS] = {
	[0] = {
		[0x01] = {os_named_file, FIELD(5), 0}, [0x02] = {os_named_file, 0, 0}, [0x04] = {os_named_file, 0, 0},
		[0x05] = {os_named_file, 0, 0}, [0x06] = {os_named_file, FIELDS(2, 10), 0}, [0x08] = {os_device, FIELDS(3, 5), 0},
		[0x09] = {prefix, 0, 0}, [0x0a] = {prefix, 0, 0}, [0x0b] = {os_named_file, 0, 0}, [0x0e] = {expand, 0, 0},
		[0x10] = {os_open_file, FIELD(1), 0}, [0x11] = {os_open_file, 0, 0}, [0x12] = {os_open_file, FIELD(4), 0},
		[0x13] = {os_open_file, FIELD(4), 0}, [0x14] = {os_open_file, 0, 0}, [0x15] = {os_open_file, 0, 0},
		[0x16] = {os_open_file, 0, 0}, [0x17] = {os_open_file, FIELD(2), 0}, [0x18] = {os_open_file, 0, 0},
		[0x19] = {os_open_file, FIELD(2), 0}, [0x1a] = {os_open_file, 0, 0}, [0x1b] = {os_open_file, FIELD(1), 0},
		[0x1c] = {os_directory_entry, FIELD(2) | FIELDS(6, 14), 0}, [0x20] = {os_device, FIELD(2), 0}, [0x21] = {os_device, FIELD(1), 0},
		[0x22] = {os_device, 0, 0}, [0x23] = {os_device, 0, 0}, [0x24] = {os_device, 0, 0}, [0x25] = {os_device, 0, 0},
		[0x27] = {system_info, 0, 0}, [0x28] = {system_info, 0, 0}, [0x29] = {os_end, 0, 0}, [0x2a] = {system_info, FIELD(1), 0},
		[0x2c] = {os_device, 0, 0}, [0x31] = {os_device, 0, 0}, [0x32] = {os_device, 0, 0},
	},
	[1] = {
		[0x01] = {os_named_file, FIELD(5), 1}, [0x02] = {os_named_file, 0, 1}, [0x03] = {os_end, 0, 1}, [0x04] = {os_named_file, 0, 2},
		[0x05] = {os_named_file, 0, 2}, [0x06] = {os_named_file, FIELDS(2, 7) | FIELDS(9, 12), 2}, [0x08] = {os_device, FIELDS(3, 6), 2},
		[0x09] = {prefix, 0, 2}, [0x0a] = {prefix, 0, 2}, [0x0b] = {os_named_file, 0, 1},
		[0x0c] = {system_info, 0, 1}, [0x0d] = {system_info, 0, 0}, [0x0e] = {expand, 0, 2}, [0x0f] = {system_info, FIELD(1), 1},
		[0x10] = {os_open_file, FIELD(1) | FIELDS(5, 10) | FIELDS(12, 15), 2}, [0x11] = {os_open_file, 0, 4},
		[0x12] = {os_open_file, FIELD(4), 4}, [0x13] = {os_open_file, FIELD(4), 4}, [0x14] = {os_open_file, 0, 1},
		[0x15] = {os_open_file, 0, 1}, [0x16] = {os_open_file, 0, 3}, [0x17] = {os_open_file, FIELD(2), 2},
		[0x18] = {os_open_file, 0, 3}, [0x19] = {os_open_file, FIELD(2), 2}, [0x1a] = {os_open_file, 0, 1},
		[0x1b] = {os_open_file, FIELD(1), 1}, [0x1c] = {os_directory_entry, FIELD(2) | FIELDS(6, 14) | FIELDS(16, 17), 5},
		[0x1d] = {os_session, 0, 0}, [0x1e] = {os_session, 0, 0}, [0x1f] = {os_session, FIELD(1), 1}, [0x20] = {os_device, FIELD(2), 2},
		[0x24] = {os_device, 0, 3}, [0x25] = {os_device, 0, 3}, [0x26] = {os_session, 0, 0},
		[0x27] = {system_info, 0, 1}, [0x28] = {system_info, 0, 1}, [0x29] = {os_end, 0, 0}, [0x2a] = {system_info, FIELD(1), 1},
		[0x2b] = {os_device, FIELD(2) | FIELDS(4, 8), 2}, [0x2c] = {os_device, FIELDS(3, 10), 2}, [0x2d] = {os_device, FIELD(5), 5},
		[0x2e] = {os_device, FIELD(5), 5}, [0x2f] = {os_device, FIELD(6), 6}, [0x30] = {os_device, FIELD(6), 6},
		[0x31] = {os_device, 0, 3}, [0x32] = {os_device, 0, 1}, [0x33] = {os_device, FIELD(3), 1}, [0x34] = {os_notify, 0, 1},
		[0x35] = {os_notify, 0, 1}, [0x36] = {os_device, 0, 2}, [0x37] = {os_reference, FIELD(2), 2},
		[0x38] = {os_reference, FIELDS(2, 3), 2}, [0x39] = {os_reference, FIELD(2), 2},
	},
};

/* Read the parameter block. */
static uint16_t prepare(struct os_call *call, const struct os_spec *spec)
{
	const struct iigs_call *row = call->inv->report->call;
	struct iigs_memory *memory = call->inv->memory;
	unsigned offset = 0;
	call->count = row->parameter_count;
	if (call->standard) {
		uint8_t bytes[2];
		if (!iigs_guest_read(memory, call->address, bytes, 2))
			return OS_PARAM;
		/* GS/OS Reference, chapter 7, The parameter count */
		unsigned count = iigs_read(bytes, 2);
		if (count < spec->minimum || count > call->count)
			return OS_COUNT;
		call->count = count;
		offset = 2;
	}
	for (unsigned i = 1; i <= call->count; ++i) {
		call->offsets[i] = offset;
		call->sizes[i] = row->parameter_bytes[i - 1];
		offset += call->sizes[i];
	}
	if (!iigs_guest_read(memory, call->address, call->block, offset))
		return OS_PARAM;
	for (unsigned i = 1; i <= call->count; ++i) {
		if ((spec->outputs & FIELD(i)) && !iigs_guest_range(memory, call->address + call->offsets[i], call->sizes[i], true))
			return OS_PARAM;
	}
	return 0;
}

uint16_t iigs_os_handler(struct iigs_invocation *inv)
{
	unsigned number = inv->report->number;
	struct os_call call = {
		.inv = inv, .os = inv->dispatch->os, .address = os_pointer(inv->report->parameter_block),
		.standard = number >> 13 != 0, .operation = number & 0x1fffu,
	};
	const struct os_spec *spec = &specs[call.standard][call.operation];
	/* GS/OS Reference, chapter 6: a routine that hears of an event cannot make calls. */
	uint16_t error = call.os->notify.running ? OS_ACTIVE : prepare(&call, spec);
	if (error)
		return error;
	error = spec->run(&call);
	for (unsigned i = 1; i <= call.count; ++i) {
		if (call.written & FIELD(i))
			iigs_guest_write(inv->memory, call.address + call.offsets[i], call.block + call.offsets[i], call.sizes[i]);
	}
	return os_finish(&call, error);
}
