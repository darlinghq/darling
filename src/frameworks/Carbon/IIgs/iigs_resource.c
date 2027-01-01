// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Resource Manager (Toolbox Reference 3, chapter 45; the format of a resource fork is in its figures 45-3 to 45-6). It reads and
// writes the forks through the open files of the operating system calls. There is no system resource file, whose number would be 1.

#define _GNU_SOURCE
#include "iigs_os_internal.h"
#include "iigs_tools_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum {
	FORK_USED = 0x1e01, BAD_FORMAT, NO_CONVERTER, NO_CURRENT, ID_USED, NOT_FOUND, FILE_NOT_FOUND, BAD_APP, NO_ID, INDEX_RANGE,
	HAS_CHANGED = 0x1e0c, OTHER_CONVERTER, DISK_FULL,
};

/* The attributes of a resource. MEMORY are those that NewHandle gets. */
enum { CHANGED = 0x20, PRELOAD = 0x40, PROTECTED = 0x80, ABSOLUTE = 0x400, CONVERT = 0x800, MEMORY = 0xc31c };

/* Sizes in a resource fork: its header, and in the map the part before the arrays, a free block and a reference record */
enum { HEADER = 0x8c, MAP = 0x20, FREE_BLOCK = 8, REFERENCE = 0x14, INDEX = MAP + FREE_BLOCK };

/* Converter routines get a reference record and the parameter block of a GS/OS Read or Write behind it. */
enum { PARAMETERS = 16, CONVERT_READ = 0, CONVERT_WRITE = 2, CONVERT_SIZE = 4 };

#define FILES 256u
#define APPLICATIONS 256u
#define CONVERTERS 10922u /* the most that an application can have */
#define FIRST_FILE 2u
#define NO_APPLICATION 0x401eu /* the ID of the Resource Manager itself */
#define IDS_END 0x08000000u

struct resource {
	uint32_t id, offset, size; /* offset and size are those in the fork */
	uint32_t handle;
	uint16_t type, attributes, owner; /* owner: of the handle */
	uint8_t purge; /* the purge level to go back to when the change is written */
	bool on_disk, kept, converted; /* kept: not purgeable. converted: what is to be written is in the fork already */
};

struct resource_file {
	bool open, writable, changed;
	uint16_t application, reference, next; /* the GS/OS reference number, or 0 for a map in memory; the file that was opened before */
	uint32_t map;                          /* the handle of the guest's map */
	dev_t device;
	ino_t inode;
	struct resource *items;
	uint32_t count, capacity;
};

struct application {
	uint16_t id, first, current, depth;
	bool read; /* SetResourceLoad */
};

struct iigs_resources {
	struct resource_file files[FILES];
	struct application applications[APPLICATIONS];
	struct { uint32_t routine; uint16_t application, type; } converters[CONVERTERS]; /* application 0: the system's */
	uint16_t current;
	/* A converter routine is running for this resource. */
	struct {
		bool active, reading;
		uint16_t file, previous; /* previous: what OpenResourceFileByID returns */
		uint32_t index, block, start, size;
	} conversion;
};

struct iigs_resources *iigs_resources_create(void)
{
	return calloc(1, sizeof(struct iigs_resources));
}

void iigs_resources_destroy(struct iigs_resources *resources)
{
	for (unsigned i = 0; resources && i < FILES; ++i)
		free(resources->files[i].items);
	free(resources);
}

static struct iigs_resources *state(const struct iigs_invocation *call)
{
	return call->dispatch->tools->resources;
}

static struct application *application(struct iigs_resources *resources, uint16_t id)
{
	for (unsigned i = 0; i < APPLICATIONS; ++i) {
		if (resources->applications[i].id == id)
			return &resources->applications[i];
	}
	return NULL;
}

uint16_t iigs_resources_switch(struct iigs_resources *resources, uint16_t id)
{
	uint16_t previous = resources->current;
	if (!id || application(resources, id))
		resources->current = id;
	return previous;
}

/* NULL if the current application has not started the Resource Manager */
static struct application *current(const struct iigs_invocation *call)
{
	return state(call)->current ? application(state(call), state(call)->current) : NULL;
}

static struct resource_file *open_file(struct iigs_resources *resources, uint32_t number)
{
	return number < FILES && resources->files[number].open ? &resources->files[number] : NULL;
}

static uint16_t current_file(const struct iigs_invocation *call)
{
	const struct application *app = current(call);
	return app ? app->current : 0;
}

/* The open file of GS/OS, unless the program has closed it */
static struct os_file *fork_of(const struct iigs_invocation *call, const struct resource_file *file)
{
	struct os_file *fork = os_open_fork(call->dispatch->os, file->reference);
	return fork && fork->identity.st_dev == file->device && fork->identity.st_ino == file->inode ? fork : NULL;
}

static uint16_t read_fork(const struct os_file *fork, uint32_t offset, void *bytes, uint32_t size)
{
	if (offset > fork->size || size > fork->size - offset)
		return OS_EOF;
	for (uint32_t done = 0; done < size; ) {
		ssize_t amount = pread(fork->fd, (uint8_t *)bytes + done, size - done, (off_t)fork->base + offset + done);
		if (amount <= 0)
			return amount ? os_errno(errno) : OS_EOF;
		done += (uint32_t)amount;
	}
	return 0;
}

static uint16_t write_all(int fd, uint32_t offset, const void *bytes, uint32_t size)
{
	for (uint32_t done = 0; done < size; ) {
		ssize_t amount = pwrite(fd, (const uint8_t *)bytes + done, size - done, (off_t)offset + done);
		if (amount <= 0)
			return amount ? os_errno(errno) : OS_IO;
		done += (uint32_t)amount;
	}
	return 0;
}

/* A call of GS/OS with some of its fields */
static uint16_t os_operation(struct iigs_invocation *call, unsigned operation, const uint32_t *fields, unsigned count, uint16_t *reference)
{
	const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_OS, (uint16_t)(0x2000u | operation));
	struct os_call os = {.inv = call, .os = call->dispatch->os, .standard = true, .operation = operation, .count = count};
	unsigned offset = 0;
	for (unsigned i = 1; i <= count; ++i) {
		os.offsets[i] = offset;
		os.sizes[i] = row->parameter_bytes[i - 1];
		offset += os.sizes[i];
		os_put(&os, i, fields[i - 1]);
	}
	if (operation == 1)
		return os_named_file(&os);
	uint16_t error = os_open_file(&os);
	if (reference)
		*reference = (uint16_t)os_arg(&os, 1);
	return error;
}

static void close_fork(struct iigs_invocation *call, uint16_t reference)
{
	(void)os_operation(call, 0x14, &(uint32_t){reference}, 1, NULL);
}

static void write_reference(uint8_t *bytes, const struct resource *resource)
{
	iigs_write(bytes, 2, resource->type);
	iigs_write(bytes + 2, 4, resource->id);
	iigs_write(bytes + 6, 4, resource->offset);
	iigs_write(bytes + 10, 2, resource->attributes);
	iigs_write(bytes + 12, 4, resource->size);
	iigs_write(bytes + 16, 4, resource->handle);
}

/* The part of a map before the reference records. The one free block goes from the end of the fork on, as the manual wants it. */
static void write_map(uint8_t bytes[INDEX], uint32_t count, uint32_t end)
{
	memset(bytes, 0, INDEX);
	iigs_write(bytes + 6, 4, HEADER);
	iigs_write(bytes + 10, 4, INDEX + count * REFERENCE);
	iigs_write(bytes + 14, 2, INDEX);
	iigs_write(bytes + 20, 4, count);
	iigs_write(bytes + 24, 4, count);
	iigs_write(bytes + 28, 2, 1);
	iigs_write(bytes + 30, 2, 1);
	iigs_write(bytes + MAP, 4, end);
	iigs_write(bytes + MAP + 4, 4, UINT32_MAX - end);
}

static void write_header(uint8_t bytes[12], uint32_t count)
{
	iigs_write(bytes, 4, 0);
	iigs_write(bytes + 4, 4, HEADER);
	iigs_write(bytes + 8, 4, INDEX + count * REFERENCE);
}

/* The block of a handle, if it is still the one that the Resource Manager knows */
static bool owned_block(const struct iigs_invocation *call, uint32_t handle, uint16_t owner, struct iigs_mm_block *block)
{
	return handle && iigs_mm_info(call->dispatch->mm, handle, block) && block->owner == owner;
}

static uint16_t memory_call(const struct iigs_invocation *call, uint8_t function, const uint32_t *arguments)
{
	uint32_t result;
	return iigs_mm_call(call->dispatch->mm, function, call->report->caller, arguments, &result);
}

/* Bring the guest's copy of the map up to date. Programs read it; what they write there counts only for LoadAbsResource. */
static uint16_t update_map(const struct iigs_invocation *call, uint16_t number)
{
	struct iigs_resources *resources = state(call);
	struct resource_file *file = &resources->files[number];
	const struct os_file *fork = file->reference ? fork_of(call, file) : NULL;
	struct iigs_mm_block block;
	uint16_t error = 0;
	if (file->count > (IIGS_RAM_SIZE - INDEX) / REFERENCE)
		return IIGS_MM_MEMORY;
	uint32_t size = INDEX + file->count * REFERENCE;
	if (!owned_block(call, file->map, file->application, &block))
		error = iigs_mm_allocate(call->dispatch->mm, size, file->application, 0, 0, &file->map);
	else if (block.size != size)
		error = memory_call(call, 0x19, (uint32_t[]){size, file->map}); /* SetHandleSize */
	if (error)
		return error;
	if (!iigs_mm_info(call->dispatch->mm, file->map, &block) || block.size != size || !iigs_guest_range(call->memory, block.address, size, true))
		return IIGS_MM_HANDLE;
	uint8_t *map = call->memory->ram + block.address;
	write_map(map, file->count, fork ? fork->size : 0);
	iigs_write(map, 4, file->next ? resources->files[file->next].map : 0);
	/* System 6.0.1 Programmer's Reference, p. 24: bit 0 is for a file that can be written to. */
	iigs_write(map + 4, 2, (file->writable ? 1u : 0) | (file->changed ? 2u : 0));
	iigs_write(map + 16, 2, file->reference);
	iigs_write(map + 18, 2, number);
	for (uint32_t i = 0; i < file->count; ++i)
		write_reference(map + INDEX + i * REFERENCE, &file->items[i]);
	return 0;
}

/* The same for the only entry that a call has changed */
static void update_entry(const struct iigs_invocation *call, const struct resource_file *file, uint32_t index)
{
	struct iigs_mm_block block;
	uint8_t bytes[REFERENCE];
	uint32_t offset = INDEX + index * REFERENCE;
	write_reference(bytes, &file->items[index]);
	if (owned_block(call, file->map, file->application, &block) && block.address && offset + REFERENCE <= block.size)
		iigs_guest_write(call->memory, block.address + offset, bytes, sizeof(bytes));
}

static bool add_item(struct resource_file *file, const struct resource *resource)
{
	if (file->count == file->capacity) {
		uint32_t capacity = file->capacity ? 2 * file->capacity : 32;
		struct resource *items = realloc(file->items, capacity * sizeof(*items));
		if (!items)
			return false;
		file->items = items;
		file->capacity = capacity;
	}
	file->items[file->count++] = *resource;
	return true;
}

/* A resource that is to be written must stay in memory until then. */
static void keep(const struct iigs_invocation *call, struct resource *resource, bool on)
{
	struct iigs_mm_block block;
	if (resource->kept == on || !owned_block(call, resource->handle, resource->owner, &block))
		return;
	if (on)
		resource->purge = (uint8_t)((block.attrs & IIGS_MM_PURGE) >> 8);
	if (!memory_call(call, 0x24, (uint32_t[]){on ? 0u : resource->purge, resource->handle})) /* SetPurge */
		resource->kept = on;
}

static void dispose(const struct iigs_invocation *call, struct resource *resource)
{
	struct iigs_mm_block block;
	if (owned_block(call, resource->handle, resource->owner, &block))
		(void)iigs_mm_dispose(call->dispatch->mm, resource->handle);
	resource->handle = 0;
	resource->kept = false;
}

static void drop_file(const struct iigs_invocation *call, struct resource_file *file)
{
	struct iigs_mm_block block;
	for (uint32_t i = 0; i < file->count; ++i)
		dispose(call, &file->items[i]);
	if (owned_block(call, file->map, file->application, &block))
		(void)iigs_mm_dispose(call->dispatch->mm, file->map);
	free(file->items);
	*file = (struct resource_file){0};
}

/* Find a resource in the current file, then in those that were opened before it, as far as the search depth goes. */
static struct resource *find(const struct iigs_invocation *call, uint32_t type, uint32_t id, uint16_t *number, uint32_t *index)
{
	struct iigs_resources *resources = state(call);
	const struct application *app = current(call);
	unsigned depth = app ? app->depth : 0;
	for (uint16_t i = current_file(call); i && depth; i = resources->files[i].next, --depth) {
		struct resource_file *file = &resources->files[i];
		for (uint32_t j = 0; j < file->count; ++j) {
			if (file->items[j].type == type && file->items[j].id == id) {
				*number = i;
				*index = j;
				return &file->items[j];
			}
		}
	}
	return NULL;
}

static uint32_t converter_for(const struct iigs_resources *resources, uint16_t type)
{
	uint32_t system = 0;
	for (unsigned i = 0; i < CONVERTERS; ++i) {
		if (resources->converters[i].type != type)
			continue;
		if (resources->converters[i].application == resources->current)
			return resources->converters[i].routine;
		if (!resources->converters[i].application)
			system = resources->converters[i].routine;
	}
	return system;
}

/* Run the converter routine of a resource (Toolbox Reference 3, p. 45-21). The buffer is that of the Read or Write in its parameter block.
 * The routine gets the addresses of the reference record and of the parameter block and the number of the command, and returns a long.
 */
static uint16_t run_converter(struct iigs_invocation *call, uint16_t number, uint32_t index, unsigned command, uint32_t buffer,
	uint32_t size, iigs_handler resume)
{
	struct iigs_resources *resources = state(call);
	const struct resource_file *file = &resources->files[number];
	struct resource resource = file->items[index];
	uint32_t routine = converter_for(resources, resource.type), handle = resources->conversion.block;
	struct iigs_mm_block block;
	if (!iigs_tool_target(call->memory, routine) || call->dispatch->guest_depth == IIGS_GUEST_DEPTH)
		return NO_CONVERTER;
	if (!handle) {
		uint16_t error = iigs_mm_allocate(call->dispatch->mm, REFERENCE + PARAMETERS, file->application, IIGS_MM_FIXED | IIGS_MM_LOCKED, 0, &handle);
		if (error)
			return error;
		resources->conversion.block = handle;
	}
	/* P. 45-24 and 45-26: to write, the record has the size of the resource in memory. */
	if (command != CONVERT_READ && owned_block(call, resource.handle, resource.owner, &block))
		resource.size = block.size;
	else if (command == CONVERT_READ && resource.attributes & ABSOLUTE)
		resource.handle = buffer;
	uint8_t bytes[REFERENCE + PARAMETERS] = {0};
	write_reference(bytes, &resource);
	iigs_write(bytes + REFERENCE, 2, 4);
	iigs_write(bytes + REFERENCE + 2, 2, file->reference);
	iigs_write(bytes + REFERENCE + 4, 4, buffer);
	iigs_write(bytes + REFERENCE + 8, 4, size);
	if (!iigs_mm_info(call->dispatch->mm, handle, &block) || !iigs_guest_write(call->memory, block.address, bytes, sizeof(bytes)))
		return IIGS_MM_HANDLE;
	iigs_write(call->guest.arguments, 4, block.address);
	iigs_write(call->guest.arguments + 4, 4, command == CONVERT_SIZE ? 0 : block.address + REFERENCE);
	iigs_write(call->guest.arguments + 8, 2, command);
	call->guest.argument_size = 10;
	call->guest.result_size = 4;
	call->guest.target = routine;
	call->guest.resume = resume;
	call->guest.native = true;
	call->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
	resources->conversion.active = true;
	resources->conversion.reading = command == CONVERT_READ;
	resources->conversion.file = number;
	resources->conversion.index = index;
	return 0;
}

static void end_conversion(struct iigs_dispatch *dispatch)
{
	struct iigs_resources *resources = dispatch->tools->resources;
	if (resources->conversion.block)
		(void)iigs_mm_dispose(dispatch->mm, resources->conversion.block);
	resources->conversion.block = 0;
	resources->conversion.active = false;
}

void iigs_resources_abandon(struct iigs_dispatch *dispatch)
{
	if (!dispatch->tools || !dispatch->tools->resources->conversion.active)
		return;
	struct iigs_resources *resources = dispatch->tools->resources;
	struct resource_file *file = &resources->files[resources->conversion.file];
	struct resource *resource = &file->items[resources->conversion.index];
	if (resources->conversion.reading && !(resource->attributes & ABSOLUTE)) {
		(void)iigs_mm_dispose(dispatch->mm, resource->handle);
		resource->handle = 0;
	}
	for (uint32_t i = 0; i < file->count; ++i)
		file->items[i].converted = false;
	end_conversion(dispatch);
}

static uint16_t preload(struct iigs_invocation *call, uint16_t number, uint32_t first, uint16_t error);
static uint16_t serve(struct iigs_invocation *call);

/* The routine has read the resource and has put it into a form for the program, perhaps in another block. */
static uint16_t resume_read(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	uint16_t number = resources->conversion.file;
	uint32_t index = resources->conversion.index;
	struct resource *resource = &resources->files[number].items[index];
	uint32_t result = iigs_read(call->returned->bytes, 4);
	uint16_t error = call->returned->registers.a;
	uint8_t bytes[4];
	struct iigs_mm_block block;
	if (!error && result)
		error = (uint16_t)result ? (uint16_t)result : NO_CONVERTER;
	bool readable = iigs_mm_info(call->dispatch->mm, resources->conversion.block, &block) &&
		iigs_guest_read(call->memory, block.address + 16, bytes, sizeof(bytes));
	end_conversion(call->dispatch);
	if (resource->attributes & ABSOLUTE) {
		call->value = resource->size;
		return error;
	}
	if (!error && (!readable || !iigs_mm_info(call->dispatch->mm, iigs_read(bytes, 4), &block)))
		error = IIGS_MM_HANDLE;
	if (error) {
		dispose(call, resource);
	} else {
		resource->handle = call->value = iigs_read(bytes, 4);
		resource->owner = block.owner;
	}
	update_entry(call, &resources->files[number], index);
	/* OpenResourceFile and OpenResourceFileByID go on with the next one. */
	unsigned function = call->report->number >> 8;
	return function == 0x0e ? error : preload(call, number, index + 1, error);
}

static uint16_t read_converted(struct iigs_invocation *call, uint16_t number, uint32_t index, uint32_t address, uint32_t size)
{
	struct os_file *fork = fork_of(call, &state(call)->files[number]);
	if (!fork)
		return OS_REF;
	uint16_t error = run_converter(call, number, index, CONVERT_READ, address, size, resume_read);
	if (error)
		end_conversion(call->dispatch);
	else
		fork->mark = state(call)->files[number].items[index].offset;
	return error;
}

static uint16_t read_plain(const struct iigs_invocation *call, const struct resource_file *file, uint32_t offset, uint32_t address, uint32_t size)
{
	const struct os_file *fork = fork_of(call, file);
	if (!fork)
		return OS_REF;
	if (!(fork->access & OS_READ))
		return OS_ACCESS;
	return iigs_guest_range(call->memory, address, size, true) ? read_fork(fork, offset, call->memory->ram + address, size) : OS_PARAM;
}

/* LoadResource. A purged resource comes back with the same handle. Without read the program gets the handle of an empty block. */
static uint16_t load(struct iigs_invocation *call, uint16_t number, uint32_t index, bool read)
{
	struct resource_file *file = &state(call)->files[number];
	struct resource *resource = &file->items[index];
	struct iigs_mm_block block;
	/* GUESS: the manual has an own call for such a resource and does not say what this one does with it. */
	if (resource->attributes & ABSOLUTE)
		return IIGS_MM_ATTR;
	bool known = owned_block(call, resource->handle, resource->owner, &block);
	call->value = resource->handle;
	if (known && (block.address || !read || !resource->size))
		return 0;
	uint32_t size = read ? resource->size : 0;
	uint16_t attributes = resource->attributes & MEMORY, error;
	if (known) {
		error = memory_call(call, 0x0a, (uint32_t[]){size, resource->owner, attributes, 0, resource->handle}); /* ReallocHandle */
	} else {
		resource->owner = file->application;
		error = iigs_mm_allocate(call->dispatch->mm, size, resource->owner, attributes, 0, &resource->handle);
	}
	if (!error && !iigs_mm_info(call->dispatch->mm, resource->handle, &block))
		error = IIGS_MM_HANDLE;
	if (!error && read && resource->attributes & CONVERT)
		error = read_converted(call, number, index, block.address, size);
	else if (!error && size)
		error = read_plain(call, file, resource->offset, block.address, size);
	if (error)
		dispose(call, resource);
	call->value = resource->handle;
	update_entry(call, file, index);
	return error;
}

static uint16_t load_resource(struct iigs_invocation *call)
{
	uint16_t number;
	uint32_t index;
	if (!find(call, call->arguments[0], call->arguments[1], &number, &index))
		return NOT_FOUND;
	return load(call, number, index, current(call)->read);
}

static uint16_t load_absolute(struct iigs_invocation *call)
{
	uint16_t number;
	uint32_t index;
	const struct resource *resource = find(call, call->arguments[2], call->arguments[3], &number, &index);
	if (!resource)
		return NOT_FOUND;
	if (!(resource->attributes & ABSOLUTE))
		return IIGS_MM_ATTR;
	const struct resource_file *file = &state(call)->files[number];
	uint32_t address = call->arguments[0], size = call->arguments[1] < resource->size ? call->arguments[1] : resource->size;
	struct iigs_mm_block map;
	uint8_t bytes[4];
	/* Without an address it is where the handle would be in the map: the program has written it there. */
	if (!address && owned_block(call, file->map, file->application, &map) && map.address &&
		INDEX + (index + 1) * REFERENCE <= map.size && iigs_guest_read(call->memory, map.address + INDEX + index * REFERENCE + 16, bytes, 4))
		address = iigs_read(bytes, 4);
	if (!address || !iigs_guest_range(call->memory, address, size, true))
		return OS_PARAM;
	if (resource->attributes & CONVERT)
		return read_converted(call, number, index, address, size);
	call->value = resource->size;
	return read_plain(call, file, resource->offset, address, size);
}

/* Changes that a program may write; with only, those of one resource */
static bool to_write(const struct resource_file *file, uint32_t index, const uint32_t *only)
{
	return (file->items[index].attributes & (CHANGED | PROTECTED)) == CHANGED && (!only || *only == index);
}

/* The routine has written the resource behind the end of the fork. Do the call again: it does not convert this one a second time. */
static uint16_t resume_write(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	struct resource_file *file = &resources->files[resources->conversion.file];
	struct resource *resource = &file->items[resources->conversion.index];
	struct os_file *fork = fork_of(call, file);
	uint32_t start = resources->conversion.start, size = resources->conversion.size, result = iigs_read(call->returned->bytes, 4);
	uint16_t error = call->returned->registers.a;
	if (!error && result)
		error = (uint16_t)result ? (uint16_t)result : OS_IO;
	if (!error && (!fork || fork->size != start + size))
		error = OS_IO;
	if (error) {
		if (fork && fork->size > start)
			fork->size = start;
		iigs_resources_abandon(call->dispatch);
		return error;
	}
	end_conversion(call->dispatch);
	resource->offset = start;
	resource->size = size;
	resource->converted = true;
	return serve(call);
}

static uint16_t write_converted(struct iigs_invocation *call, uint16_t number, uint32_t index, uint32_t size)
{
	struct iigs_resources *resources = state(call);
	const struct resource *resource = &resources->files[number].items[index];
	struct os_file *fork = fork_of(call, &resources->files[number]);
	struct iigs_mm_block block;
	if (!fork)
		return OS_REF;
	if (size > OS_MAX_FILE - fork->size)
		return DISK_FULL;
	if (!owned_block(call, resource->handle, resource->owner, &block))
		return HAS_CHANGED;
	resources->conversion.start = fork->mark = fork->size;
	resources->conversion.size = size;
	return run_converter(call, number, index, CONVERT_WRITE, block.address, size, resume_write);
}

static uint16_t resume_size(struct iigs_invocation *call)
{
	const struct iigs_resources *resources = state(call);
	uint16_t error = call->returned->registers.a;
	if (!error)
		error = write_converted(call, resources->conversion.file, resources->conversion.index, iigs_read(call->returned->bytes, 4));
	if (error)
		iigs_resources_abandon(call->dispatch);
	return error;
}

/* Copy one resource into the new fork, from memory or from the old fork. */
static uint16_t copy_resource(const struct iigs_invocation *call, const struct os_file *fork, int fd, uint32_t offset,
	const struct resource *resource, bool from_memory, uint32_t *size)
{
	struct iigs_mm_block block;
	*size = resource->size;
	if (from_memory) {
		if (!owned_block(call, resource->handle, resource->owner, &block))
			return HAS_CHANGED;
		*size = block.address ? block.size : 0;
	}
	if (*size > OS_MAX_FILE - offset)
		return DISK_FULL;
	if (from_memory)
		return !*size ? 0 : iigs_guest_range(call->memory, block.address, *size, false) ?
			write_all(fd, offset, call->memory->ram + block.address, *size) : IIGS_MM_HANDLE;
	if (resource->offset > fork->size || *size > fork->size - resource->offset)
		return BAD_FORMAT;
	return *size ? os_copy(fd, offset, fork->fd, (uint64_t)fork->base + resource->offset, *size) : 0;
}

/* Write a new fork without gaps: the header, the map and the resources. */
static uint16_t write_file(struct iigs_invocation *call, struct resource_file *file, struct os_file *fork, const uint32_t *only)
{
	uint32_t count = 0;
	for (uint32_t i = 0; i < file->count; ++i)
		count += file->items[i].on_disk || to_write(file, i, only);
	uint32_t map_size = INDEX + count * REFERENCE, offset = HEADER + map_size;
	if (map_size > OS_MAX_FILE - HEADER)
		return DISK_FULL;
	uint8_t *bytes = malloc(offset), *entry = bytes + HEADER + INDEX;
	int fd = bytes ? os_host_unnamed() : -1;
	uint16_t error = !bytes ? IIGS_MM_MEMORY : fd < 0 ? os_errno(errno) : read_fork(fork, 0, bytes, HEADER); /* It has a memo of the program. */
	for (uint32_t i = 0; !error && i < file->count; ++i) {
		struct resource copy = file->items[i];
		bool changed = to_write(file, i, only);
		if (!copy.on_disk && !changed)
			continue;
		uint32_t size;
		error = copy_resource(call, fork, fd, offset, &file->items[i], changed && !copy.converted, &size);
		copy.offset = offset;
		copy.size = size;
		copy.handle = 0;
		copy.attributes &= (uint16_t)~CHANGED;
		write_reference(entry, &copy);
		entry += REFERENCE;
		offset += size;
	}
	if (!error) {
		write_header(bytes, count);
		write_map(bytes + HEADER, count, offset);
		error = write_all(fd, 0, bytes, HEADER + map_size);
	}
	if (!error)
		error = os_replace_fork(call->dispatch->os, fork, fd, offset);
	if (error) {
		if (fd >= 0)
			close(fd);
		free(bytes);
		return error;
	}
	file->changed = false;
	entry = bytes + HEADER + INDEX;
	for (uint32_t i = 0; i < file->count; ++i) {
		struct resource *resource = &file->items[i];
		bool changed = to_write(file, i, only);
		if (resource->on_disk || changed) {
			resource->on_disk = true;
			resource->offset = iigs_read(entry + 6, 4);
			resource->size = iigs_read(entry + 12, 4);
			entry += REFERENCE;
		}
		if (changed) {
			resource->attributes &= (uint16_t)~CHANGED;
			keep(call, resource, false);
		}
		file->changed |= to_write(file, i, NULL);
	}
	free(bytes);
	return 0;
}

/* Write the changes of a file, or of one resource. The routines of converted resources run first, one after the other. */
static uint16_t save(struct iigs_invocation *call, uint16_t number, const uint32_t *only, bool compact)
{
	struct iigs_resources *resources = state(call);
	struct resource_file *file = &resources->files[number];
	if (!file->changed && !compact)
		return 0;
	if (!file->writable)
		return OS_ACCESS;
	struct os_file *fork = fork_of(call, file);
	uint16_t error = fork ? 0 : OS_REF;
	for (uint32_t i = 0; !error && i < file->count; ++i) {
		const struct resource *resource = &file->items[i];
		if (!to_write(file, i, only) || !(resource->attributes & CONVERT) || resource->converted)
			continue;
		/* The size of a resource with a fixed place does not change, and its routine is not asked. */
		error = resource->attributes & ABSOLUTE ? write_converted(call, number, i, resource->size) :
			run_converter(call, number, i, CONVERT_SIZE, 0, 0, resume_size);
		if (!error)
			return 0;
		end_conversion(call->dispatch);
	}
	if (!error)
		error = write_file(call, file, fork, only);
	for (uint32_t i = 0; i < file->count; ++i)
		file->items[i].converted = false;
	return error ? error : update_map(call, number);
}

/* Close a file. If its changes cannot be written, it stays open; the same if a converter routine runs, and then the call is done again. */
static uint16_t close_file(struct iigs_invocation *call, uint16_t number, bool write)
{
	struct iigs_resources *resources = state(call);
	struct resource_file *file = &resources->files[number];
	uint16_t error = write ? save(call, number, NULL, false) : 0;
	if (error || call->guest.resume)
		return error;
	if (file->reference)
		error = fork_of(call, file) ? os_operation(call, 0x14, &(uint32_t){file->reference}, 1, NULL) : OS_REF;
	struct application *app = application(resources, file->application);
	uint16_t next = file->next, *link = &app->first;
	while (*link != number)
		link = &resources->files[*link].next;
	*link = next;
	if (app->current == number)
		app->current = next;
	drop_file(call, file);
	for (uint16_t i = app->first; i; i = resources->files[i].next) {
		if (resources->files[i].next == next)
			(void)update_map(call, i);
	}
	return error;
}

static uint16_t close_files(struct iigs_invocation *call, const struct application *app, bool write)
{
	uint16_t first_error = 0;
	while (app->first) {
		uint16_t number = app->first, error = close_file(call, number, write);
		if (call->guest.resume)
			return 0;
		if (!first_error)
			first_error = error;
		if (app->first == number)
			break;
	}
	return first_error;
}

static uint16_t close_resource_file(struct iigs_invocation *call)
{
	uint16_t number = (uint16_t)call->arguments[0];
	if (number)
		return open_file(state(call), number) ? close_file(call, number, true) : FILE_NOT_FOUND;
	return current(call) ? close_files(call, current(call), true) : 0;
}

static uint16_t stop_application(struct iigs_invocation *call, struct application *app, bool write)
{
	struct iigs_resources *resources = state(call);
	uint16_t error = close_files(call, app, write);
	if (app->first)
		return error;
	for (unsigned i = 0; i < CONVERTERS; ++i) {
		if (resources->converters[i].application == app->id)
			resources->converters[i].type = 0;
	}
	if (resources->current == app->id)
		resources->current = 0;
	*app = (struct application){0};
	return error;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	return current(call) ? stop_application(call, current(call), true) : 0;
}

static uint16_t reset(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	for (unsigned i = 0; i < APPLICATIONS; ++i) {
		if (resources->applications[i].id)
			(void)stop_application(call, &resources->applications[i], false);
	}
	memset(resources->converters, 0, sizeof(resources->converters));
	return 0;
}

static uint16_t start(const struct iigs_invocation *call, uint16_t id)
{
	struct iigs_resources *resources = state(call);
	if (!id || iigs_id_status(call->dispatch->mm, id))
		return IIGS_MM_ID;
	if (!application(resources, id)) {
		struct application *app = application(resources, 0);
		if (!app)
			return IIGS_MM_MEMORY;
		*app = (struct application){.id = id, .depth = UINT16_MAX, .read = true};
	}
	resources->current = id;
	return 0;
}

static uint16_t start_up(struct iigs_invocation *call)
{
	return start(call, (uint16_t)call->arguments[0]);
}

/* The path of a file, as GS/OS has it */
static uint16_t find_path(struct iigs_invocation *call, uint32_t address, struct os_location *location)
{
	struct iigs_os *os = call->dispatch->os;
	const struct os_call input = {.inv = call, .os = os, .standard = true};
	char name[OS_PATH], path[OS_PATH];
	uint16_t error = os_string(&input, address, name);
	if (!error)
		error = os_expand(os, name, 0, true, path);
	return error ? error : os_resolve(os, path, location);
}

static uint16_t create_resource_file(struct iigs_invocation *call)
{
	const uint32_t *arguments = call->arguments;
	uint32_t fields[] = {arguments[3], arguments[2], arguments[1], arguments[0], 5};
	uint16_t error = os_operation(call, 1, fields, 5, NULL);
	bool created = !error;
	if (error == OS_EXISTS) {
		fields[4] = 0x8005; /* Add the fork to the file that is there. */
		error = os_operation(call, 1, fields, 5, NULL);
	}
	/* A fork that is in use is reported before a file that is open. */
	if (error && error != OS_HAS_FORK && error != OS_BUSY)
		return error;
	struct os_location location;
	struct os_metadata metadata;
	error = find_path(call, arguments[3], &location);
	if (error)
		return error;
	error = location.exists ? os_metadata_read(&location, &metadata, NULL) : OS_FILE;
	if (!error && metadata.resource_eof)
		error = FORK_USED;
	else if (!error && call->dispatch->os->volumes[location.volume - 1].read_only)
		error = OS_PROTECTED;
	else if (!error && !created && !(metadata.access & OS_WRITE))
		error = OS_ACCESS;
	else if (!error && os_is_open(call->dispatch->os, &location.stat))
		error = OS_BUSY;
	if (!error) {
		uint8_t bytes[HEADER + INDEX] = {0};
		struct os_fork fork = {.fd = os_host_unnamed(), .size = sizeof(bytes)};
		write_header(bytes, 0);
		write_map(bytes + HEADER, 0, sizeof(bytes));
		error = fork.fd < 0 ? os_errno(errno) : write_all(fork.fd, 0, bytes, sizeof(bytes));
		metadata.resource = true;
		metadata.access |= OS_BACKUP;
		if (!error)
			error = os_metadata_write(&location, &metadata, &fork);
		if (fork.fd >= 0)
			close(fork.fd);
	}
	close(location.parent);
	return error;
}

/* Take the resources of a map, which is in a fork or in memory. The list of free space is of no use here and is not looked at.
 *
 * QUIRK: a file with a resource whose ID is 0 can be opened, although the manual calls that ID invalid. Not documented. Evidence: the
 * files of released programs have such resources, so they must have opened (inference); system versions unknown.
 * Test: iigs_resources_calls (foreign_files).
 */
static uint16_t read_map(const struct iigs_invocation *call, struct resource_file *file, const struct os_file *fork, const uint8_t *map,
	uint32_t size)
{
	uint32_t index = iigs_read(map + 14, 2), count = iigs_read(map + 24, 4);
	if (index < MAP || index > size || count > (size - index) / REFERENCE || count > iigs_read(map + 20, 4))
		return BAD_FORMAT;
	for (uint32_t i = 0; i < count; ++i) {
		const uint8_t *entry = map + index + i * REFERENCE;
		struct resource resource = {
			.type = (uint16_t)iigs_read(entry, 2), .id = iigs_read(entry + 2, 4), .offset = iigs_read(entry + 6, 4),
			.attributes = (uint16_t)(iigs_read(entry + 10, 2) & ~(unsigned)CHANGED), .size = iigs_read(entry + 12, 4), .on_disk = fork,
		};
		if (!resource.type || resource.id >= IDS_END)
			return BAD_FORMAT;
		if (fork && resource.size && (resource.offset < HEADER || (uint64_t)resource.offset + resource.size > fork->size))
			return BAD_FORMAT;
		if (!fork) {
			struct iigs_mm_block block;
			resource.handle = iigs_read(entry + 16, 4);
			resource.owner = file->application;
			/* Technical Note 83: the low byte of a handle that is NIL can be anything. */
			if (!(resource.handle & 0x00ffff00u))
				resource.handle = 0;
			else if (!owned_block(call, resource.handle, resource.owner, &block))
				return BAD_FORMAT;
		}
		if (!add_item(file, &resource))
			return IIGS_MM_MEMORY;
	}
	return 0;
}

static uint16_t read_fork_map(const struct iigs_invocation *call, struct resource_file *file, const struct os_file *fork)
{
	uint8_t header[HEADER];
	uint16_t error = read_fork(fork, 0, header, sizeof(header));
	if (error)
		return error;
	uint32_t offset = iigs_read(header + 4, 4), size = iigs_read(header + 8, 4);
	if (iigs_read(header, 4) || offset < HEADER || offset > fork->size || size < MAP)
		return BAD_FORMAT;
	/* System 6.0.1 Programmer's Reference, p. 24 */
	if (size > fork->size - offset)
		return OS_EOF;
	uint8_t *map = malloc(size);
	error = map ? read_fork(fork, offset, map, size) : IIGS_MM_MEMORY;
	if (!error)
		error = read_map(call, file, fork, map, size);
	free(map);
	return error;
}

/* GUESS: a map that is in memory belongs to resources that are in memory too, whose handles it has. The manual says only that the file is
 * opened from there. */
static uint16_t read_memory_map(const struct iigs_invocation *call, struct resource_file *file, uint32_t address)
{
	uint8_t bytes[MAP];
	if (!iigs_guest_read(call->memory, address, bytes, sizeof(bytes)))
		return BAD_FORMAT;
	uint32_t size = iigs_read(bytes + 10, 4);
	if (size < MAP || !iigs_guest_range(call->memory, address, size, false))
		return BAD_FORMAT;
	uint16_t error = read_map(call, file, NULL, call->memory->ram + address, size);
	for (uint32_t i = 0; error && i < file->count; ++i)
		file->items[i].handle = 0; /* They stay the program's. */
	return error;
}

/* Load the resources from first on that are marked for it, then answer the call that has opened the file. After an error close it. */
static uint16_t preload(struct iigs_invocation *call, uint16_t number, uint32_t first, uint16_t error)
{
	struct iigs_resources *resources = state(call);
	const struct resource_file *file = &resources->files[number];
	for (uint32_t i = first; !error && i < file->count; ++i) {
		if ((file->items[i].attributes & (PRELOAD | ABSOLUTE)) != PRELOAD)
			continue;
		error = load(call, number, i, true);
		if (call->guest.resume)
			return 0;
	}
	if (error)
		(void)close_file(call, number, false);
	call->value = call->report->number >> 8 == 0x2e ? resources->conversion.previous : error ? 0 : number;
	return error;
}

static uint16_t open_resource(struct iigs_invocation *call, uint16_t access, uint32_t map, uint32_t path)
{
	struct iigs_resources *resources = state(call);
	struct iigs_os *os = call->dispatch->os;
	struct application *app = current(call);
	if (!app)
		return BAD_APP;
	uint16_t number = FIRST_FILE, reference = 0, error = 0;
	while (number < FILES && resources->files[number].open)
		++number;
	if (number == FILES)
		return NO_ID;
	struct resource_file file = {.open = true, .application = app->id, .next = app->first};
	if (map) {
		error = read_memory_map(call, &file, map);
	} else {
		/* GUESS: the file is safe from a program that closes all of its own (GS/OS Technical Note 13, internal levels). */
		bool internal = os->internal_level;
		os->internal_level = true;
		error = os_operation(call, 0x10, (uint32_t[]){0, path, access, 1}, 4, &reference);
		os->internal_level = internal;
		if (error)
			return error;
		const struct os_file *fork = os_open_fork(os, reference);
		file.reference = reference;
		file.writable = (fork->access & OS_WRITE) != 0;
		file.device = fork->identity.st_dev;
		file.inode = fork->identity.st_ino;
		error = read_fork_map(call, &file, fork);
	}
	struct resource_file *slot = &resources->files[number];
	*slot = file;
	if (!error)
		error = update_map(call, number);
	if (error) {
		if (reference)
			close_fork(call, reference);
		drop_file(call, slot);
		return error;
	}
	app->first = app->current = number;
	return preload(call, number, 0, 0);
}

static uint16_t open_resource_file(struct iigs_invocation *call)
{
	return open_resource(call, (uint16_t)call->arguments[0], call->arguments[1], call->arguments[2]);
}

/* System 6.0.1 Programmer's Reference, p. 26 */
static uint16_t open_by_id(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	uint16_t owner = (uint16_t)call->arguments[1];
	uint32_t path;
	resources->conversion.previous = resources->current ? resources->current : NO_APPLICATION;
	uint16_t error = start(call, owner);
	if (!error)
		error = iigs_loader_path(call, owner, &path);
	if (!error)
		error = open_resource(call, (uint16_t)call->arguments[0], 0, path);
	if (!call->guest.resume)
		call->value = resources->conversion.previous;
	return error;
}

static uint16_t update_resource_file(struct iigs_invocation *call)
{
	uint16_t number = (uint16_t)call->arguments[0];
	return open_file(state(call), number) ? save(call, number, NULL, false) : FILE_NOT_FOUND;
}

static uint16_t compact(struct iigs_invocation *call)
{
	uint16_t number = (uint16_t)call->arguments[1];
	if (call->arguments[0])
		return OS_PARAM;
	return open_file(state(call), number) ? save(call, number, NULL, true) : FILE_NOT_FOUND;
}

static uint16_t add_resource(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	uint16_t number = current_file(call);
	uint32_t handle = call->arguments[0], id = call->arguments[3];
	struct resource resource = {
		.id = id, .type = (uint16_t)call->arguments[2], .attributes = (uint16_t)(call->arguments[1] | CHANGED), .handle = handle,
	};
	if (!number)
		return NO_CURRENT;
	struct resource_file *file = &resources->files[number];
	if (!file->writable)
		return OS_ACCESS;
	if (!resource.type || !id || id >= IDS_END)
		return BAD_FORMAT;
	for (uint32_t i = 0; i < file->count; ++i) {
		if (file->items[i].type == resource.type && file->items[i].id == id)
			return ID_USED;
	}
	struct iigs_mm_block block;
	if (!iigs_mm_info(call->dispatch->mm, handle, &block))
		return IIGS_MM_HANDLE;
	/* The manual forbids the handle of another resource. */
	for (unsigned i = 0; i < FILES; ++i) {
		for (uint32_t j = 0; j < resources->files[i].count; ++j) {
			if (resources->files[i].items[j].handle == handle)
				return IIGS_MM_HANDLE;
		}
	}
	resource.owner = block.owner;
	if (!add_item(file, &resource))
		return IIGS_MM_MEMORY;
	keep(call, &file->items[file->count - 1], true);
	file->changed = true;
	return update_map(call, number);
}

/* RemoveResource, MarkResourceChange, SetResourceID and SetResourceAttr */
static uint16_t change_resource(struct iigs_invocation *call)
{
	unsigned function = call->report->number >> 8;
	bool removes = function == 0x0f;
	uint32_t value = call->arguments[0];
	uint16_t number;
	uint32_t index;
	struct resource *resource = find(call, call->arguments[!removes], call->arguments[removes ? 1 : 2], &number, &index);
	if (!resource)
		return NOT_FOUND;
	struct resource_file *file = &state(call)->files[number];
	/* System 6.0.1 Programmer's Reference, p. 24 */
	bool unmark = function == 0x10 && !value;
	if (!file->writable && !unmark)
		return OS_ACCESS;
	if (removes) {
		dispose(call, resource);
		memmove(resource, resource + 1, (--file->count - index) * sizeof(*resource));
	} else if (function == 0x1a) {
		if (!value || value >= IDS_END)
			return BAD_FORMAT;
		for (uint32_t i = 0; i < file->count; ++i) {
			if (i != index && file->items[i].type == resource->type && file->items[i].id == value)
				return ID_USED;
		}
		resource->id = value;
	} else {
		if (function == 0x1c)
			resource->attributes = (uint16_t)value;
		else if (value)
			resource->attributes |= CHANGED;
		else
			resource->attributes &= (uint16_t)~CHANGED;
		keep(call, resource, resource->attributes & CHANGED);
	}
	file->changed |= !unmark;
	return update_map(call, number);
}

/* ReleaseResource and DetachResource */
static uint16_t release_resource(struct iigs_invocation *call)
{
	bool detach = call->report->number >> 8 == 0x18;
	uint16_t number;
	uint32_t index;
	struct iigs_mm_block block;
	struct resource *resource = find(call, call->arguments[!detach], call->arguments[detach ? 1 : 2], &number, &index);
	if (!resource)
		return NOT_FOUND;
	if (resource->attributes & CHANGED)
		return HAS_CHANGED;
	if (detach)
		resource->handle = 0;
	else if (call->arguments[0] & 0x8000)
		dispose(call, resource);
	else if (owned_block(call, resource->handle, resource->owner, &block))
		return memory_call(call, 0x24, (uint32_t[]){call->arguments[0], resource->handle}); /* SetPurge */
	update_entry(call, &state(call)->files[number], index);
	return 0;
}

static uint16_t write_resource(struct iigs_invocation *call)
{
	uint16_t number;
	uint32_t index;
	if (!find(call, call->arguments[0], call->arguments[1], &number, &index))
		return NOT_FOUND;
	return to_write(&state(call)->files[number], index, NULL) ? save(call, number, &index, false) : 0;
}

/* HomeResourceFile, GetResourceAttr and GetResourceSize */
static uint16_t get_resource(struct iigs_invocation *call)
{
	uint16_t number;
	uint32_t index;
	const struct resource *resource = find(call, call->arguments[0], call->arguments[1], &number, &index);
	if (!resource)
		return NOT_FOUND;
	unsigned function = call->report->number >> 8;
	call->value = function == 0x15 ? number : function == 0x1b ? resource->attributes : resource->size;
	return 0;
}

static uint16_t match_handle(struct iigs_invocation *call)
{
	const struct iigs_resources *resources = state(call);
	uint32_t handle = call->arguments[1];
	struct iigs_mm_block block;
	for (unsigned i = 0; handle && i < FILES; ++i) {
		for (uint32_t j = 0; j < resources->files[i].count; ++j) {
			const struct resource *resource = &resources->files[i].items[j];
			if (resource->handle != handle || !owned_block(call, handle, resource->owner, &block))
				continue;
			uint8_t bytes[REFERENCE];
			write_reference(bytes, resource); /* which starts with the type and the ID */
			return iigs_guest_write(call->memory, call->arguments[0], bytes, 6) ? 0 : OS_PARAM;
		}
	}
	return NOT_FOUND;
}

/* CountTypes, GetIndType, CountResources and GetIndResource */
static uint16_t count_resources(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	const struct application *app = current(call);
	unsigned function = call->report->number >> 8, depth = app ? app->depth : 0;
	bool types = function < 0x22, indexed = function & 1;
	uint32_t type = call->arguments[0], wanted = call->arguments[types ? 0 : 1], count = 0;
	uint8_t known[0x10000 / 8] = {0};
	for (uint16_t i = current_file(call); i && depth; i = resources->files[i].next, --depth) {
		const struct resource_file *file = &resources->files[i];
		for (uint32_t j = 0; j < file->count; ++j) {
			const struct resource *resource = &file->items[j];
			uint8_t *byte = &known[resource->type >> 3], bit = (uint8_t)(1u << (resource->type & 7));
			if (types ? *byte & bit : resource->type != type)
				continue;
			*byte |= bit;
			if (++count == wanted && indexed) {
				call->value = types ? resource->type : resource->id;
				return 0;
			}
		}
	}
	if (indexed)
		return INDEX_RANGE;
	call->value = count;
	return 0;
}

static uint16_t unique_id(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	uint32_t range = call->arguments[0], type = call->arguments[1];
	if (!current_file(call))
		return NO_CURRENT;
	if (range > 0x7fe && range != 0xffff)
		return NO_ID;
	uint32_t last = range == 0xffff ? 0x7fe : range;
	for (range = range == 0xffff ? 0 : range; range <= last; ++range) {
		uint8_t used[0x10000 / 8] = {!range}; /* 0 is no ID. */
		for (uint16_t i = current(call)->first; i; i = resources->files[i].next) {
			const struct resource_file *file = &resources->files[i];
			for (uint32_t j = 0; j < file->count; ++j) {
				if (file->items[j].type == type && file->items[j].id >> 16 == range)
					used[(file->items[j].id & 0xffff) >> 3] |= (uint8_t)(1u << (file->items[j].id & 7));
			}
		}
		for (uint32_t id = 0; id < 0x10000; ++id) {
			if (!(used[id >> 3] & 1u << (id & 7))) {
				call->value = range << 16 | id;
				return 0;
			}
		}
	}
	return NO_ID;
}

static uint16_t set_converter(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	uint32_t routine = call->arguments[0];
	uint16_t type = (uint16_t)call->arguments[1], flags = (uint16_t)call->arguments[2], app = flags & 2 ? 0 : resources->current;
	if (!type || flags > 3)
		return OS_PARAM;
	if (!(flags & 2) && !app)
		return BAD_APP;
	unsigned slot = CONVERTERS, free_slot = CONVERTERS;
	for (unsigned i = 0; i < CONVERTERS; ++i) {
		if (resources->converters[i].type == type && resources->converters[i].application == app)
			slot = i;
		else if (!resources->converters[i].type && free_slot == CONVERTERS)
			free_slot = i;
	}
	if (slot < CONVERTERS) {
		if (resources->converters[slot].routine != routine)
			return OTHER_CONVERTER;
		if (!(flags & 1))
			resources->converters[slot].type = 0;
		return 0;
	}
	if (!(flags & 1))
		return 0;
	if (!iigs_tool_target(call->memory, routine))
		return OS_PARAM;
	if (free_slot == CONVERTERS)
		return IIGS_MM_MEMORY;
	resources->converters[free_slot].routine = routine;
	resources->converters[free_slot].application = app;
	resources->converters[free_slot].type = type;
	return 0;
}

/* GetOpenFileRefNum and GetMapHandle, for a file, or for the current one with 0 */
static uint16_t get_file(struct iigs_invocation *call)
{
	uint16_t number = (uint16_t)call->arguments[0];
	const struct resource_file *file = open_file(state(call), number ? number : current_file(call));
	if (!file)
		return FILE_NOT_FOUND;
	call->value = call->report->number >> 8 == 0x1f ? file->reference : file->map;
	return 0;
}

/* The calls that ask for or change what the Resource Manager remembers of the current application */
static uint16_t settings(struct iigs_invocation *call)
{
	struct iigs_resources *resources = state(call);
	struct application *app = current(call);
	uint16_t value = (uint16_t)call->arguments[0];
	const struct resource_file *file;
	switch (call->report->number >> 8) {
	case 0x04: call->value = IIGS_RESOURCE_VERSION; return 0;
	case 0x06: call->value = 1; return 0;
	case 0x11:
		file = open_file(resources, value);
		if (!app || !file || file->application != app->id)
			return FILE_NOT_FOUND;
		app->current = value;
		return 0;
	case 0x12: call->value = current_file(call); return call->value ? 0 : NO_CURRENT;
	case 0x13:
		if (value != NO_APPLICATION && (!value || !application(resources, value)))
			return BAD_APP;
		resources->current = value == NO_APPLICATION ? 0 : value;
		return 0;
	case 0x14: call->value = app ? app->id : NO_APPLICATION; return 0;
	case 0x24:
		call->value = !app || app->read;
		if (app && !(value & 0x8000))
			app->read = value != 0;
		return 0;
	default:
		call->value = app ? app->depth : UINT16_MAX;
		if (app && value)
			app->depth = value;
		return 0;
	}
}

static uint16_t serve(struct iigs_invocation *call)
{
	static const iigs_handler calls[] = {
		[0x01] = reset, [0x02] = start_up, [0x03] = shut_down, [0x04] = settings, [0x05] = reset, [0x06] = settings,
		[0x09] = create_resource_file, [0x0a] = open_resource_file, [0x0b] = close_resource_file, [0x0c] = add_resource,
		[0x0d] = update_resource_file, [0x0e] = load_resource, [0x0f] = change_resource, [0x10] = change_resource, [0x11] = settings,
		[0x12] = settings, [0x13] = settings, [0x14] = settings, [0x15] = get_resource, [0x16] = write_resource, [0x17] = release_resource,
		[0x18] = release_resource, [0x19] = unique_id, [0x1a] = change_resource, [0x1b] = get_resource, [0x1c] = change_resource,
		[0x1d] = get_resource, [0x1e] = match_handle, [0x1f] = get_file, [0x20] = count_resources, [0x21] = count_resources,
		[0x22] = count_resources, [0x23] = count_resources, [0x24] = settings, [0x25] = settings, [0x26] = get_file,
		[0x27] = load_absolute, [0x28] = set_converter, [0x2e] = open_by_id, [0x2f] = compact,
	};
	return calls[call->report->number >> 8](call);
}

static uint16_t resource_call(struct iigs_invocation *call)
{
	/* GUESS: a converter routine cannot use the Resource Manager. The manual does not mention that it would. */
	if (state(call)->conversion.active || !call->dispatch->os)
		return OS_BUSY;
	return serve(call);
}

static const iigs_handler handlers[] = {
	[0x01] = resource_call, [0x02] = resource_call, [0x03] = resource_call, [0x04] = resource_call, [0x05] = resource_call,
	[0x06] = resource_call, [0x09] = resource_call, [0x0a] = resource_call, [0x0b] = resource_call, [0x0c] = resource_call,
	[0x0d] = resource_call, [0x0e] = resource_call, [0x0f] = resource_call, [0x10] = resource_call, [0x11] = resource_call,
	[0x12] = resource_call, [0x13] = resource_call, [0x14] = resource_call, [0x15] = resource_call, [0x16] = resource_call,
	[0x17] = resource_call, [0x18] = resource_call, [0x19] = resource_call, [0x1a] = resource_call, [0x1b] = resource_call,
	[0x1c] = resource_call, [0x1d] = resource_call, [0x1e] = resource_call, [0x1f] = resource_call, [0x20] = resource_call,
	[0x21] = resource_call, [0x22] = resource_call, [0x23] = resource_call, [0x24] = resource_call, [0x25] = resource_call,
	[0x26] = resource_call, [0x27] = resource_call, [0x28] = resource_call, [0x2e] = resource_call, [0x2f] = resource_call,
};
const struct iigs_handler_table iigs_resource_handlers = IIGS_HANDLER_TABLE(handlers);
