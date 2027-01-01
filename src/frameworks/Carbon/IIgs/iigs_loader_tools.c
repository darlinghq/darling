// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of the System Loader (GS/OS Reference, chapter 8), with which a program loads others or parts of itself

#include "iigs_os_internal.h"
#include "iigs_tools_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum {
	NO_ENTRY = 0x1101, BAD_PATH = 0x1103, NOT_LOAD_FILE = 0x1104, FILE_VERSION = 0x1107,
	BAD_USER = 0x1108, BAD_RECORD = 0x110a,
};

/* Our own limits. The guest has 16 MB. */
#define LOAD_FILES 256u
#define LOAD_BYTES 0x2000000u

/* The path of a file as the guest gets it from LGetPathname, which returns an address: a Pascal string, and a GS/OS string */
struct path_blocks { uint32_t handles[2]; };

struct load_file {
	uint16_t owner, number; /* 0: free */
	char *path;             /* NULL for a file that was in memory */
	struct iigs_omf *omf;   /* NULL when only the path is remembered */
	struct iigs_omf_image image;
	struct path_blocks strings;
	uint32_t size;
	time_t modified;
	bool primary, no_special, forget; /* forget: only the blocks stay */
};

struct iigs_loader {
	struct load_file files[LOAD_FILES];
	struct path_blocks program;
	uint32_t bytes;
	uint16_t current; /* the ID of the program that was loaded last */
	/* The load that is going on. The program's initialization segments run in it. */
	struct load_file *pending;
	size_t next;
	bool restart, new_owner;
};

static uint32_t memory_call(struct iigs_dispatch *dispatch, uint8_t function, uint32_t first, uint32_t second)
{
	const uint32_t arguments[] = {first, second};
	uint32_t result;
	(void)iigs_mm_call(dispatch->mm, function, 0, arguments, &result);
	return result;
}

/* Lock the block of a segment and keep it, or let it be purged. */
static void protect(struct iigs_dispatch *dispatch, uint32_t handle, bool on)
{
	(void)memory_call(dispatch, 0x24, on ? 0 : 3, handle);  /* SetPurge */
	(void)memory_call(dispatch, on ? 0x20 : 0x22, handle, 0); /* HLock, HUnlock */
}

static void free_paths(struct iigs_dispatch *dispatch, struct path_blocks *blocks, uint16_t owner)
{
	for (unsigned i = 0; i < 2; ++i) {
		struct iigs_mm_block block;
		if (blocks->handles[i] && iigs_mm_info(dispatch->mm, blocks->handles[i], &block) && block.owner == owner)
			(void)iigs_mm_dispose(dispatch->mm, blocks->handles[i]);
		blocks->handles[i] = 0;
	}
}

/* Take a file out of memory, and out of the table too unless its path is to stay. */
static void drop(struct iigs_dispatch *dispatch, struct load_file *file, bool keep_path)
{
	iigs_omf_unload(dispatch->mm, &file->image);
	iigs_omf_free(file->omf);
	file->omf = NULL;
	dispatch->loader->bytes -= file->size;
	file->size = 0;
	free_paths(dispatch, &file->strings, file->owner);
	if (keep_path && file->path)
		return;
	free(file->path);
	*file = (struct load_file){0};
}

void iigs_loader_abandon(struct iigs_dispatch *dispatch)
{
	struct iigs_loader *loader = dispatch->loader;
	if (!loader || !loader->pending)
		return;
	uint16_t owner = loader->pending->owner;
	drop(dispatch, loader->pending, loader->restart);
	loader->pending = NULL;
	if (loader->new_owner)
		iigs_id_delete(dispatch->mm, owner);
}

void iigs_loader_clear(struct iigs_dispatch *dispatch)
{
	struct iigs_loader *loader = dispatch->loader;
	if (!loader)
		return;
	iigs_loader_abandon(dispatch);
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		if (loader->files[i].owner)
			drop(dispatch, &loader->files[i], false);
	}
	free_paths(dispatch, &loader->program, dispatch->launch.owner);
	free(loader);
	dispatch->loader = NULL;
}

static struct load_file *find_file(const struct iigs_dispatch *dispatch, uint16_t owner, uint16_t number)
{
	for (unsigned i = 0; owner && i < LOAD_FILES; ++i) {
		struct load_file *file = &dispatch->loader->files[i];
		if (file->owner == owner && file->number == number)
			return file;
	}
	return NULL;
}

/* The program that iigs_dispatch_launch has started is file 1 of its ID, but not one of ours. */
static const char *program_path(const struct iigs_dispatch *dispatch, uint16_t owner, uint16_t number)
{
	return number == 1 && owner && dispatch->launch.owner == owner && dispatch->os ? dispatch->os->program : NULL;
}

static struct iigs_omf_image *find_image(const struct iigs_dispatch *dispatch, uint16_t owner, uint16_t number)
{
	struct load_file *file = find_file(dispatch, owner, number);
	if (file)
		return file->omf ? &file->image : NULL;
	return number == 1 && owner && dispatch->image && dispatch->image->owner == owner ? dispatch->image : NULL;
}

bool iigs_loader_jump(struct iigs_dispatch *dispatch, uint32_t instruction, uint32_t *target)
{
	if (iigs_omf_jump(dispatch->mm, dispatch->image, instruction, target, NULL))
		return true;
	for (unsigned i = 0; dispatch->loader && i < LOAD_FILES; ++i) {
		if (dispatch->loader->files[i].omf &&
			iigs_omf_jump(dispatch->mm, &dispatch->loader->files[i].image, instruction, target, NULL))
			return true;
	}
	return false;
}

/* The full path that a string of the guest stands for */
static uint16_t full_path(struct iigs_invocation *call, uint32_t string, bool standard, char path[OS_PATH])
{
	struct iigs_os *os = call->dispatch->os;
	if (!os)
		return OS_ACTIVE;
	struct os_call input = {.inv = call, .os = os, .standard = standard};
	char given[OS_PATH];
	uint16_t error = os_string(&input, string, given);
	return error ? error : os_expand(os, given, 0, true, path);
}

static uint16_t find_load_file(const struct iigs_os *os, const char *path, struct os_location *location, struct os_metadata *metadata)
{
	uint16_t error = os_resolve(os, path, location);
	if (error)
		return error;
	if (!location->exists)
		error = OS_FILE;
	else if (!S_ISREG(location->stat.st_mode))
		error = NOT_LOAD_FILE;
	else
		error = os_metadata_read(location, metadata, NULL);
	unsigned type = metadata->type.type;
	/* $30 to $3F since System 6.0.1 (its Programmer's Reference, p. 37) */
	if (!error && !(type >= 0xb3 && type <= 0xbe) && !(type >= 0x30 && type <= 0x3f))
		error = NOT_LOAD_FILE;
	if (error)
		close(location->parent);
	return error;
}

static uint16_t read_load_file(struct iigs_invocation *call, struct load_file *file, uint8_t **bytes, uint32_t *size)
{
	struct os_location location;
	struct os_metadata metadata;
	uint16_t error = find_load_file(call->dispatch->os, file->path, &location, &metadata);
	if (error)
		return error;
	*size = os_size(location.stat.st_size);
	int fd = -1;
	if (!(metadata.access & OS_READ))
		error = OS_ACCESS;
	else if (!*size || *size > OS_MAX_FILE)
		error = NOT_LOAD_FILE;
	else if ((fd = os_open_subject(&location, O_RDONLY)) < 0)
		error = os_errno(errno);
	else if (!(*bytes = malloc(*size)))
		error = OS_MEMORY;
	for (uint32_t done = 0; !error && done < *size;) {
		ssize_t amount = pread(fd, *bytes + done, *size - done, done);
		if (amount > 0)
			done += (uint32_t)amount;
		else if (!amount || errno != EINTR)
			error = amount ? os_errno(errno) : OS_EOF;
	}
	file->modified = metadata.modified;
	if (fd >= 0)
		close(fd);
	close(location.parent);
	return error;
}

/* Read a load file, from its path or from where a parameter block of the guest says, and find a place for its static segments. */
static uint16_t open_image(struct iigs_invocation *call, struct load_file *file, uint32_t parameters)
{
	struct iigs_loader *loader = call->dispatch->loader;
	uint8_t *read = NULL;
	const uint8_t *bytes;
	uint32_t size;
	uint16_t error = 0;
	if (file->path) {
		error = read_load_file(call, file, &read, &size);
		bytes = read;
	} else {
		uint8_t block[6];
		if (!iigs_guest_read(call->memory, parameters, block, sizeof(block)))
			return OS_PARAM;
		uint32_t address = os_pointer(iigs_read(block, 4));
		size = iigs_read(block + 4, 2);
		if (!size || !iigs_guest_range(call->memory, address, size, false))
			return OS_PARAM;
		bytes = call->memory->ram + address;
	}
	if (!error && size > LOAD_BYTES - loader->bytes)
		error = IIGS_MM_MEMORY;
	struct iigs_omf_error problem;
	if (!error && !(file->omf = iigs_omf_parse(bytes, size, &problem)))
		error = problem.code ? problem.code : BAD_RECORD;
	free(read);
	if (error)
		return error;
	file->size = size;
	loader->bytes += size;
	/* InitialLoad: with the flag no static segment goes into the memory that a standard Apple II has too. */
	if (!iigs_omf_prepare(file->omf, call->dispatch->mm, file->owner, file->no_special ? IIGS_MM_NO_SPECIAL : 0, &file->image, NULL))
		return IIGS_MM_MEMORY;
	file->image.libraries = call->dispatch->libraries;
	return 0;
}

static uint16_t new_file(struct iigs_invocation *call, struct load_file description, const char *path, uint32_t parameters,
	struct load_file **result)
{
	struct load_file *file = call->dispatch->loader->files;
	for (; file->owner; ++file) {
		if (file == &call->dispatch->loader->files[LOAD_FILES - 1])
			return IIGS_MM_MEMORY;
	}
	if (path && !(description.path = strdup(path)))
		return IIGS_MM_MEMORY;
	*file = description;
	uint16_t error = open_image(call, file, parameters);
	if (error)
		drop(call->dispatch, file, false);
	else
		*result = file;
	return error;
}

/* The result of InitialLoad and Restart. The loader returns zeros when the file has no direct-page/stack segment (chapter 2). */
static uint16_t loaded(struct iigs_invocation *call, const struct iigs_omf_image *image)
{
	uint8_t result[10];
	bool none = !image->direct_page || image->stack_handle;
	iigs_write(result, 2, image->owner);
	iigs_write(result + 2, 4, image->entry);
	iigs_write(result + 6, 2, none ? 0 : image->direct_page);
	iigs_write(result + 8, 2, none ? 0 : image->stack - image->direct_page + 1u);
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : OS_PARAM;
}

/* Load the static segments one after the other. An initialization segment runs as soon as it is loaded. */
static uint16_t continue_loading(struct iigs_invocation *call)
{
	struct iigs_loader *loader = call->dispatch->loader;
	struct load_file *file = loader->pending;
	struct iigs_omf_image *image = &file->image;
	while (loader->next < image->count) {
		size_t index = loader->next++;
		const struct iigs_omf_segment *segment = iigs_omf_segment(file->omf, index);
		uint32_t address = image->segments[index].address;
		bool initialization = (segment->kind & IIGS_OMF_TYPE) == IIGS_OMF_INIT;
		if (!address || segment->kind & IIGS_OMF_DYNAMIC || (loader->restart && !initialization && !(segment->kind & IIGS_OMF_RELOAD)))
			continue;
		if (!iigs_omf_materialize_static(call->dispatch->mm, image, index, NULL)) {
			iigs_loader_abandon(call->dispatch);
			return BAD_RECORD;
		}
		if (initialization) {
			call->guest.target = address + segment->entry;
			call->guest.resume = continue_loading;
			call->guest.native = true;
			call->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
			return 0;
		}
	}
	loader->pending = NULL;
	loader->current = file->owner;
	uint16_t error = loaded(call, image);
	if (file->forget) { /* The blocks stay with the user ID. */
		free(image->segments);
		*image = (struct iigs_omf_image){0};
		drop(call->dispatch, file, false);
	}
	return error;
}

static uint16_t start_loading(struct iigs_invocation *call, struct load_file *file, bool restart, bool new_owner)
{
	struct iigs_loader *loader = call->dispatch->loader;
	loader->pending = file;
	loader->next = 0;
	loader->restart = restart;
	loader->new_owner = new_owner;
	return continue_loading(call);
}

static uint16_t initial_load(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	uint16_t owner = (uint16_t)call->arguments[0];
	uint32_t input = call->arguments[1];
	unsigned type = call->report->number == 0x2011 ? call->arguments[3] : 0;
	if (type > 4)
		return OS_PARAM;
	if (type == 3) /* an entry of the loader's own table, which ours does not have in memory */
		return NO_ENTRY;
	char path[OS_PATH];
	uint16_t error = type < 2 ? full_path(call, input, type, path) : 0;
	if (error)
		return error;
	bool new_owner = !(owner & 0xff);
	if (new_owner)
		error = iigs_id_new(dispatch->mm, owner & 0xf000 ? owner & 0xf000 : 0x1000, &owner);
	else if (iigs_id_status(dispatch->mm, owner))
		error = BAD_USER;
	else if (find_file(dispatch, owner, 1))
		error = OS_BUSY;
	if (error)
		return error;
	struct load_file *file;
	error = new_file(call, (struct load_file){
		.owner = owner, .number = 1, .primary = true, .no_special = call->arguments[2] != 0, .forget = type == 4,
	}, type < 2 ? path : NULL, input, &file);
	if (error) {
		if (new_owner)
			iigs_id_delete(dispatch->mm, owner);
		return error;
	}
	return start_loading(call, file, false, new_owner);
}

static bool in_memory(struct iigs_dispatch *dispatch, const struct iigs_omf_image *image, size_t index)
{
	struct iigs_mm_block block;
	return image->segments[index].materialized && iigs_mm_info(dispatch->mm, image->segments[index].handle, &block) &&
		block.owner == image->owner && block.address;
}

static bool holds(const struct iigs_omf_image *image, uint32_t address, const char **name, uint32_t *offset)
{
	for (size_t i = 0; image && i < image->count; ++i) {
		const struct iigs_omf_segment *segment = iigs_omf_segment(image->file, i);
		uint32_t start = image->segments[i].address;
		if (image->segments[i].materialized && address >= start && address - start < segment->size) {
			*name = segment->name;
			*offset = address - start;
			return true;
		}
	}
	return false;
}

bool iigs_dispatch_locate(const struct iigs_dispatch *dispatch, uint32_t address, const char **name, uint32_t *offset)
{
	if (holds(dispatch->image, address, name, offset))
		return true;
	for (unsigned i = 0; dispatch->loader && i < LOAD_FILES; ++i) {
		if (dispatch->loader->files[i].omf && holds(&dispatch->loader->files[i].image, address, name, offset))
			return true;
	}
	return false;
}

static bool is_static(const struct iigs_omf_image *image, size_t index)
{
	return image->segments[index].handle && !(iigs_omf_segment(image->file, index)->kind & IIGS_OMF_DYNAMIC);
}

static uint16_t restart(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	uint16_t owner = (uint16_t)call->arguments[0];
	if (!owner || iigs_id_status(dispatch->mm, owner))
		return BAD_USER;
	struct load_file *file = find_file(dispatch, owner, 1);
	if (!file) {
		/* The running program itself. The embedder starts it again when it is told to. */
		const struct iigs_omf_image *image = find_image(dispatch, owner, 1);
		return image ? loaded(call, image) : NO_ENTRY;
	}
	bool complete = file->omf != NULL;
	for (size_t i = 0; complete && i < file->image.count; ++i)
		complete = !is_static(&file->image, i) || in_memory(dispatch, &file->image, i);
	if (complete) {
		for (size_t i = 0; i < file->image.count; ++i) {
			if (is_static(&file->image, i))
				protect(dispatch, file->image.segments[i].handle, true);
		}
		return start_loading(call, file, true, false);
	}
	if (!file->path)
		return NO_ENTRY;
	drop(dispatch, file, true);
	uint16_t error = open_image(call, file, 0);
	if (error) {
		drop(dispatch, file, true);
		return error;
	}
	return start_loading(call, file, false, false);
}

/* LoadSegNum: a file that was changed since it was loaded has other segments. */
static uint16_t check_unchanged(const struct iigs_dispatch *dispatch, const struct iigs_omf_image *image)
{
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		const struct load_file *file = &dispatch->loader->files[i];
		if (&file->image != image || !file->path)
			continue;
		struct os_location location;
		struct os_metadata metadata;
		uint16_t error = find_load_file(dispatch->os, file->path, &location, &metadata);
		if (error)
			return error;
		close(location.parent);
		return metadata.modified == file->modified ? 0 : FILE_VERSION;
	}
	return 0;
}

static uint16_t load_segment(struct iigs_dispatch *dispatch, struct iigs_omf_image *image, uint16_t number, uint32_t *address)
{
	if (!image || !number || number > image->count)
		return NO_ENTRY;
	size_t index = number - 1u;
	struct iigs_loaded_segment *segment = &image->segments[index];
	const struct iigs_omf_segment *description = iigs_omf_segment(image->file, index);
	if (!in_memory(dispatch, image, index)) {
		uint16_t error = check_unchanged(dispatch, image);
		if (error)
			return error;
		if (description->kind & IIGS_OMF_DYNAMIC) {
			if (!iigs_omf_load_segment(dispatch->mm, image, index, NULL))
				return IIGS_MM_MEMORY;
		} else {
			/* A static segment can only be where it was: the others have its address in them. */
			struct iigs_mm_block block;
			if (!segment->handle || !iigs_mm_info(dispatch->mm, segment->handle, &block) || block.owner != image->owner)
				return NO_ENTRY;
			if (!block.address) {
				const uint32_t arguments[] = {
					description->size, image->owner, block.attrs | IIGS_MM_ADDRESS, segment->address, segment->handle,
				};
				uint32_t unused;
				error = iigs_mm_call(dispatch->mm, 0x0a, 0, arguments, &unused); /* ReallocHandle */
				if (error)
					return error;
			}
			if (!iigs_omf_materialize_static(dispatch->mm, image, index, NULL))
				return BAD_RECORD;
		}
	}
	if (!(description->kind & IIGS_OMF_DYNAMIC))
		protect(dispatch, segment->handle, true);
	*address = segment->address;
	return 0;
}

static uint16_t load_segment_number(struct iigs_invocation *call)
{
	struct iigs_omf_image *image = find_image(call->dispatch, (uint16_t)call->arguments[0], (uint16_t)call->arguments[1]);
	return load_segment(call->dispatch, image, (uint16_t)call->arguments[2], &call->value);
}

/* All static segments, without running any: for a file that LoadSegName needs */
static uint16_t load_static(struct iigs_dispatch *dispatch, struct iigs_omf_image *image)
{
	for (size_t i = 0; i < image->count; ++i) {
		if (is_static(image, i) && !iigs_omf_materialize_static(dispatch->mm, image, i, NULL))
			return BAD_RECORD;
	}
	return 0;
}

/* The file of a program with this path, loaded if it is not. created is set when only this call wants it. */
static uint16_t named_file(struct iigs_invocation *call, uint16_t owner, const char *path, struct iigs_omf_image **image,
	uint16_t *number, struct load_file **created)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	const char *program = program_path(dispatch, owner, 1);
	*number = 1;
	if (program && os_equal(program, path) && (*image = find_image(dispatch, owner, 1)))
		return 0;
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		struct load_file *file = &dispatch->loader->files[i];
		if (file->owner != owner || !file->path || !os_equal(file->path, path))
			continue;
		*number = file->number;
		*image = &file->image;
		if (file->omf)
			return 0;
		uint16_t error = open_image(call, file, 0);
		if (!error)
			error = load_static(dispatch, &file->image);
		if (error)
			drop(dispatch, file, true);
		return error;
	}
	*number = 2;
	while (find_file(dispatch, owner, *number))
		++*number;
	uint16_t error = new_file(call, (struct load_file){.owner = owner, .number = *number}, path, 0, created);
	if (error)
		return error;
	*image = &(*created)->image;
	return load_static(dispatch, *image);
}

static uint16_t load_segment_name(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	uint16_t owner = (uint16_t)call->arguments[0], number;
	if (!owner || iigs_id_status(dispatch->mm, owner))
		return BAD_USER;
	char path[OS_PATH], name[OS_PATH];
	uint16_t error = full_path(call, call->arguments[1], false, path);
	struct os_call input = {.inv = call, .os = dispatch->os};
	if (!error)
		error = os_string(&input, call->arguments[2], name);
	if (error)
		return error;
	struct iigs_omf_image *image;
	struct load_file *created = NULL;
	error = named_file(call, owner, path, &image, &number, &created);
	size_t index = 0;
	while (!error && strcmp(iigs_omf_segment(image->file, index)->name, name)) {
		if (++index == image->count)
			error = NO_ENTRY;
	}
	uint32_t address;
	if (!error)
		error = load_segment(dispatch, image, (uint16_t)(index + 1), &address);
	if (error) {
		if (created)
			drop(dispatch, created, false);
		return error;
	}
	uint8_t result[10];
	iigs_write(result, 4, address);
	iigs_write(result + 4, 2, owner);
	iigs_write(result + 6, 2, number);
	iigs_write(result + 8, 2, (uint32_t)index + 1);
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : OS_PARAM;
}

/* Unload one segment, or with the number 0 all dynamic ones. */
static bool unload(struct iigs_dispatch *dispatch, struct iigs_omf_image *image, uint16_t number, bool only_dynamic)
{
	bool found = false;
	for (size_t i = 0; image && i < image->count; ++i) {
		if ((number && number != i + 1) || !image->segments[i].materialized || (only_dynamic && is_static(image, i)))
			continue;
		iigs_omf_release_segment(dispatch->mm, image, i);
		found = true;
	}
	return found;
}

static uint16_t unload_number(struct iigs_dispatch *dispatch, uint16_t owner, uint16_t file_number, uint16_t number)
{
	if (file_number)
		return unload(dispatch, find_image(dispatch, owner, file_number), number, !number) ? 0 : NO_ENTRY;
	bool found = dispatch->image && dispatch->image->owner == owner && unload(dispatch, dispatch->image, number, true);
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		struct load_file *file = &dispatch->loader->files[i];
		if (file->owner == owner && file->omf && unload(dispatch, &file->image, number, true))
			found = true;
	}
	return found ? 0 : NO_ENTRY;
}

static uint16_t unload_segment_number(struct iigs_invocation *call)
{
	return unload_number(call->dispatch, (uint16_t)call->arguments[0], (uint16_t)call->arguments[1], (uint16_t)call->arguments[2]);
}

/* Find the segment with an address in it. In a jump table the address is that of an entry, and means the segment that this jumps to. */
static bool containing(struct iigs_invocation *call, const struct iigs_omf_image *image, uint16_t *file_number, uint16_t *number)
{
	uint32_t address = call->arguments[0];
	for (size_t i = 0; i < image->count; ++i) {
		const struct iigs_omf_segment *segment = iigs_omf_segment(image->file, i);
		if (!in_memory(call->dispatch, image, i) || address < image->segments[i].address ||
			address - image->segments[i].address >= segment->size)
			continue;
		*number = (uint16_t)(i + 1);
		if ((segment->kind & IIGS_OMF_TYPE) == IIGS_OMF_JUMP_TABLE) {
			uint32_t offset = address - image->segments[i].address;
			uint8_t entry[6];
			if (offset < segment->jump_offset || (offset - segment->jump_offset) % 14 || segment->size - offset < 14 ||
				!iigs_guest_read(call->memory, address, entry, sizeof(entry)))
				return false;
			*file_number = (uint16_t)iigs_read(entry + 2, 2);
			*number = (uint16_t)iigs_read(entry + 4, 2);
		}
		return *file_number && *number;
	}
	return false;
}

static uint16_t unload_segment_address(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	const struct iigs_omf_image *image = dispatch->image;
	uint16_t file_number = 1, number;
	bool found = image && containing(call, image, &file_number, &number);
	for (unsigned i = 0; !found && i < LOAD_FILES; ++i) {
		const struct load_file *file = &dispatch->loader->files[i];
		if (!file->omf)
			continue;
		image = &file->image;
		file_number = file->number;
		found = containing(call, image, &file_number, &number);
	}
	uint16_t error = found ? unload_number(dispatch, image->owner, file_number, number) : NO_ENTRY;
	if (error)
		return error;
	uint8_t result[6];
	iigs_write(result, 2, image->owner);
	iigs_write(result + 2, 2, file_number);
	iigs_write(result + 4, 2, number);
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : OS_PARAM;
}

static uint16_t get_user(struct iigs_invocation *call)
{
	const struct iigs_dispatch *dispatch = call->dispatch;
	char path[OS_PATH];
	uint16_t error = full_path(call, call->arguments[0], call->report->number == 0x2111, path);
	if (error)
		return error;
	const char *program = program_path(dispatch, dispatch->launch.owner, 1);
	if (program && os_equal(program, path)) {
		call->value = dispatch->launch.owner;
		return 0;
	}
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		const struct load_file *file = &dispatch->loader->files[i];
		if (file->path && os_equal(file->path, path)) {
			call->value = file->owner;
			return 0;
		}
	}
	return NO_ENTRY;
}

static uint16_t path_address(struct iigs_invocation *call, uint16_t owner, uint16_t number, bool standard, uint32_t *address)
{
	struct iigs_mm *mm = call->dispatch->mm;
	struct load_file *file = find_file(call->dispatch, owner, number);
	const char *path = file ? file->path : program_path(call->dispatch, owner, number);
	if (!path)
		return NO_ENTRY;
	size_t length = strlen(path);
	unsigned header = standard ? 2 : 1;
	if (length >= OS_PATH || (!standard && length > 255))
		return BAD_PATH;
	uint8_t bytes[OS_PATH + 2];
	iigs_write(bytes, header, (uint32_t)length);
	memcpy(bytes + header, path, length);
	uint32_t size = (uint32_t)length + header, *handle = &(file ? &file->strings : &call->dispatch->loader->program)->handles[standard];
	struct iigs_mm_block block;
	if (*handle && (!iigs_mm_info(mm, *handle, &block) || block.owner != owner))
		*handle = 0; /* The program has disposed of it, with its other blocks. */
	if (*handle && (!block.address || block.size < size)) {
		(void)iigs_mm_dispose(mm, *handle);
		*handle = 0;
	}
	if (!*handle) {
		uint16_t error = iigs_mm_allocate(mm, size, owner, IIGS_MM_FIXED | IIGS_MM_LOCKED, 0, handle);
		if (error)
			return error;
	}
	if (!iigs_mm_info(mm, *handle, &block) || !iigs_guest_write(call->memory, block.address, bytes, size))
		return IIGS_MM_HANDLE;
	*address = block.address;
	return 0;
}

static uint16_t get_path(struct iigs_invocation *call)
{
	return path_address(call, (uint16_t)call->arguments[0], (uint16_t)call->arguments[1], call->report->number == 0x2211, &call->value);
}

static bool replace_path(char **path, const char *old, const char *new_path)
{
	if (!*path || !os_equal(*path, old))
		return true;
	char *copy = strdup(new_path);
	if (!copy)
		return false;
	free(*path);
	*path = copy;
	return true;
}

static uint16_t rename_path(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	char old[OS_PATH], new_path[OS_PATH];
	uint16_t error = full_path(call, call->arguments[0], true, old);
	if (!error)
		error = full_path(call, call->arguments[1], true, new_path);
	bool done = !error && replace_path(&dispatch->os->program, old, new_path);
	for (unsigned i = 0; done && i < LOAD_FILES; ++i)
		done = replace_path(&dispatch->loader->files[i].path, old, new_path);
	return error ? error : done ? 0 : OS_MEMORY;
}

/* Of a program that stays in memory to be started again: throw the dynamic segments away, and lock the others or let them go. */
static void keep_static(struct iigs_dispatch *dispatch, struct iigs_omf_image *image, bool on)
{
	for (size_t i = 0; i < image->count; ++i) {
		if (is_static(image, i))
			protect(dispatch, image->segments[i].handle, on);
		else
			(void)iigs_omf_unload_segment(dispatch->mm, image, i);
	}
	if (image->stack_handle)
		protect(dispatch, image->stack_handle, on);
}

static void keep_program(struct iigs_dispatch *dispatch, uint16_t owner, bool on)
{
	if (dispatch->image && dispatch->image->owner == owner)
		keep_static(dispatch, dispatch->image, on);
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		struct load_file *file = &dispatch->loader->files[i];
		if (file->owner == owner && file->omf)
			keep_static(dispatch, &file->image, on);
	}
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	uint16_t owner = (uint16_t)call->arguments[0], flags = (uint16_t)call->arguments[1];
	if (!owner)
		owner = dispatch->image ? dispatch->image->owner : dispatch->loader->current;
	if (!owner || iigs_id_status(dispatch->mm, owner))
		return NO_ENTRY;
	call->value = owner;
	if (flags && flags != 0x8000) {
		/* Everything else that the program has goes at once. */
		uint16_t main = owner & 0xf0ff;
		keep_program(dispatch, owner, true);
		(void)memory_call(dispatch, 0x25, 3, main); /* SetPurgeAll */
		(void)memory_call(dispatch, 0x23, main, 0); /* HUnlockAll */
		keep_program(dispatch, owner, true);
		(void)memory_call(dispatch, 0x13, main, 0); /* PurgeAll */
		keep_program(dispatch, owner, false);
		return 0;
	}
	if (dispatch->image && dispatch->image->owner == owner) {
		iigs_omf_unload(dispatch->mm, dispatch->image);
		dispatch->image = NULL;
	}
	for (unsigned i = 0; i < LOAD_FILES; ++i) {
		struct load_file *file = &dispatch->loader->files[i];
		if (file->owner == owner)
			drop(dispatch, file, flags && file->primary);
	}
	(void)memory_call(dispatch, 0x11, owner, 0); /* DisposeAll */
	if (!flags) {
		iigs_id_delete(dispatch->mm, owner);
		if (dispatch->launch.owner == owner)
			dispatch->launch.owner = 0;
	}
	return 0;
}

static bool prepared(struct iigs_dispatch *dispatch)
{
	return dispatch->loader || (dispatch->loader = calloc(1, sizeof(*dispatch->loader)));
}

uint16_t iigs_loader_path(struct iigs_invocation *call, uint16_t owner, uint32_t *address)
{
	return prepared(call->dispatch) ? path_address(call, owner, 1, true, address) : IIGS_MM_MEMORY;
}

static uint16_t housekeeping(struct iigs_invocation *call)
{
	switch (call->report->number >> 8) {
	case 0x01: iigs_loader_clear(call->dispatch); break;
	case 0x04: call->value = IIGS_LOADER_VERSION; break;
	case 0x06: call->value = 1; break;
	}
	return 0;
}

static uint16_t loader_call(struct iigs_invocation *call)
{
	static const iigs_handler calls[0x23] = {
		[0x09] = initial_load, [0x0a] = restart, [0x0b] = load_segment_number, [0x0c] = unload_segment_number,
		[0x0d] = load_segment_name, [0x0e] = unload_segment_address, [0x10] = get_user, [0x11] = get_path, [0x12] = shut_down,
		[0x13] = rename_path, [0x20] = initial_load, [0x21] = get_user, [0x22] = get_path,
	};
	struct iigs_dispatch *dispatch = call->dispatch;
	if (!prepared(dispatch))
		return IIGS_MM_MEMORY;
	/* An initialization segment cannot load others. */
	return dispatch->loader->pending ? OS_BUSY : calls[call->report->number >> 8](call);
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = housekeeping, [0x03] = housekeeping, [0x04] = housekeeping, [0x05] = housekeeping,
	[0x06] = housekeeping,
	[0x09] = loader_call, [0x0a] = loader_call, [0x0b] = loader_call, [0x0c] = loader_call, [0x0d] = loader_call,
	[0x0e] = loader_call, [0x10] = loader_call, [0x11] = loader_call, [0x12] = loader_call, [0x13] = loader_call,
	[0x20] = loader_call, [0x21] = loader_call, [0x22] = loader_call,
};
const struct iigs_handler_table iigs_loader_handlers = IIGS_HANDLER_TABLE(handlers);
