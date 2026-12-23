/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_hostlib.h"
#include "emu_arm64_vm.h"
#include "../emu_bridge.h"
#include "../emu_host_call.h"
#include "../emu_hostlib.h"

#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <libavcodec/avcodec.h>
#include <libavcodec/defs.h>
#include <libavcodec/version.h>
#include <libavformat/avformat.h>
#include <libavformat/version.h>
#include <libavutil/error.h>
#include <libavutil/opt.h>
#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define MAX_LIBRARIES 32

struct hostlib_handle {
	void* dso;
	const struct emu_hl_library* description;
};

enum hostlib_op {
	HOSTLIB_MEM_NONE,
	HOSTLIB_MEM_ALLOC,
	HOSTLIB_MEM_ALLOC_ARRAY,
	HOSTLIB_MEM_FREE,
	HOSTLIB_MEM_FREEP,
	HOSTLIB_AVIO_ALLOC,
	HOSTLIB_AVIO_FREE,
	HOSTLIB_AVIO_READ,
	HOSTLIB_AVIO_SEEK,
	HOSTLIB_AVIO_SIZE,
	HOSTLIB_FORMAT_ALLOC,
	HOSTLIB_FORMAT_FREE,
	HOSTLIB_FORMAT_OPEN,
	HOSTLIB_FORMAT_PROBE,
	HOSTLIB_FORMAT_CLOSE,
	HOSTLIB_PACKET_SIDE_DATA_GET,
	HOSTLIB_CODEC_FIND,
	HOSTLIB_CODEC_ALLOC,
	HOSTLIB_CODEC_FREE,
	HOSTLIB_CODEC_PARAMETERS,
	HOSTLIB_CODEC_OPEN,
	HOSTLIB_OPT_ARRAY_SIZE,
	HOSTLIB_OPT_ARRAY,
};

struct hostlib_symbol {
	const void* target;
	const struct emu_hl_library* library;
	const struct emu_hl_func* function;
	enum hostlib_op memory_op;
	void (*release)(void*);
	void (*avio_free)(AVIOContext**);
	void (*format_free)(AVFormatContext*);
	void (*codec_free)(AVCodecContext**);
};

typedef uint32_t hostlib_stub[4];

struct hostlib_string {
	struct hostlib_string* next;
	uintptr_t guest;
	uint64_t owner;
	size_t size;
	char contents[];
};

// Host and guest storage have separate lifetimes and share an entry while
// the guest holds the allocation. Only the host address goes to libavutil.
struct hostlib_buffer {
	struct hostlib_buffer* next;
	void* host;
	uintptr_t guest;
	uint64_t owner;
	size_t size;
	struct hostlib_io* io;
};

struct hostlib_io {
	struct hostlib_io* next;
	struct hostlib_buffer* buffer;
	struct hostlib_format* format;
	AVIOContext* native;
	uintptr_t guest;
	uint64_t owner;
	uintptr_t opaque;
	uintptr_t read;
	uintptr_t seek;
	bool busy;
};

struct hostlib_mapping {
	uintptr_t address;
	uint64_t owner;
	size_t size;
};

struct hostlib_format {
	struct hostlib_format* next;
	struct hostlib_io* io;
	AVFormatContext* native;
	uintptr_t guest;
	uint64_t owner;
	struct hostlib_mapping streams;
	struct hostlib_mapping payload;
	bool busy;
};

struct hostlib_codec {
	struct hostlib_codec* next;
	const AVCodec* native;
	uintptr_t guest;
	uint64_t owner;
};

struct hostlib_decoder {
	struct hostlib_decoder* next;
	AVCodecContext* native;
	uintptr_t guest;
	uint64_t owner;
};

struct hostlib_io_call {
	struct emu_arm64_vm* vm;
	const struct darling_emu_arm64_state* state;
	emu_arm64_hostlib_callback callback;
	struct hostlib_io* io;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct hostlib_handle libraries[MAX_LIBRARIES];
static size_t library_count;
static struct hostlib_symbol symbols[DARLING_EMU_DLSYM_MAX_SLOTS];
static size_t symbol_count;
static hostlib_stub* stubs;
static struct hostlib_string* strings;
static struct hostlib_buffer* buffers;
static struct hostlib_io* io_contexts;
static struct hostlib_format* formats;
static struct hostlib_codec* codecs;
static struct hostlib_decoder* decoders;
static _Thread_local const struct hostlib_io_call* io_call;
// The message for dlerror(): the last failed open or lookup of this thread, until read.
static _Thread_local char last_error[PATH_MAX + 96];

static void set_error(const char* format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(last_error, sizeof(last_error), format, args);
	va_end(args);
}

void emu_arm64_hostlib_fork_lock(void)
{
	pthread_mutex_lock(&lock);
}

void emu_arm64_hostlib_fork_unlock(bool child)
{
	if (child)
		lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	else
		pthread_mutex_unlock(&lock);
}

static const struct emu_hl_library* describe_library(const char* name, char* soname, size_t capacity)
{
	const char* basename = strrchr(name, '/');
	basename = basename ? basename + 1 : name;
	const size_t length = strlen(basename);
	if (!length)
		return NULL;
	for (size_t i = 0; i < emu_hl_library_count; ++i) {
		const struct emu_hl_library* library = emu_hl_libraries[i];
		if (!library->darwin_arm64)
			continue;
		for (const char* entry = library->soname; *entry; entry += strspn(entry, " ")) {
			const size_t size = strcspn(entry, " ");
			const bool exact = size == length;
			const bool unversioned = size > length && entry[length] == '.' && length > 3 &&
				strcmp(basename + length - 3, ".so") == 0;
			if ((exact || unversioned) && size < capacity && strncmp(entry, basename, length) == 0) {
				memcpy(soname, entry, size);
				soname[size] = '\0';
				return library;
			}
			entry += size;
		}
	}
	return NULL;
}

uintptr_t emu_arm64_hostlib_open(struct emu_arm64_vm* vm, uintptr_t address)
{
	char name[PATH_MAX];
	char soname[PATH_MAX];
	if (emu_arm64_vm_read_string(vm, address, name, sizeof(name)) != 0) {
		set_error("invalid library name");
		return 0;
	}
	const struct emu_hl_library* description = describe_library(name, soname, sizeof(soname));
	if (!description) {
		set_error("%s: library not available to ARM64 programs", name);
		return 0;
	}
	void* dso = dlopen(soname, RTLD_LOCAL | RTLD_NOW);
	if (!dso) {
		const char* error = dlerror();
		set_error("%s", error ? error : soname);
		return 0;
	}

	pthread_mutex_lock(&lock);
	size_t i = 0;
	for (; i < library_count && libraries[i].dso != dso; ++i)
		;
	const bool added = i == library_count && library_count < MAX_LIBRARIES;
	if (added)
		libraries[library_count++] = (struct hostlib_handle){ dso, description };
	const uintptr_t token = i < library_count ? i + 1 : 0;
	pthread_mutex_unlock(&lock);
	if (!added)
		dlclose(dso);
	if (!token)
		set_error("%s: too many libraries open", name);
	return token;
}

// Integer-only aggregates which both Darwin ARM64 and the host pass in a single
// integer register. Recursive checks exclude pointers and FP members.
static bool integer_aggregate(const struct emu_hl_library* lib, uint16_t index)
{
	const struct emu_hl_type* t = &lib->types[index];
	const struct emu_hl_type_layout a = lib->darwin_arm64->types[index];
	if (a.size != t->size[EMU_HL_ABI_X86_64] || a.align != t->align[EMU_HL_ABI_X86_64] ||
		(a.size != 1 && a.size != 2 && a.size != 4 && a.size != 8))
		return false;
	if (t->kind == EMU_HL_SINT || t->kind == EMU_HL_UINT)
		return true;
	if (t->kind != EMU_HL_STRUCT || t->count == 0 || (t->flags & EMU_HL_F_BITFIELDS))
		return false;
	for (uint32_t i = t->first; i < t->first + t->count; ++i) {
		if (lib->fields[i].offset_bits[EMU_HL_ABI_X86_64] != lib->darwin_arm64->field_offsets[i] ||
			!integer_aggregate(lib, lib->fields[i].type))
			return false;
	}
	return true;
}

static bool value_supported(const struct emu_hl_library* lib, uint16_t index)
{
	const struct emu_hl_type* t = &lib->types[index];
	if (t->kind != EMU_HL_FLOAT)
		return integer_aggregate(lib, index);
	const unsigned size = lib->darwin_arm64->types[index].size;
	return (size == 4 || size == 8) && size == t->size[EMU_HL_ABI_X86_64];
}

static bool returns_string(const struct emu_hl_library* lib, const struct emu_hl_func* fn)
{
	const struct emu_hl_type* pointer = &lib->types[lib->types[fn->type].ref];
	if (pointer->kind != EMU_HL_POINTER || !(pointer->flags & EMU_HL_F_CONST) ||
		!(lib->types[pointer->ref].flags & EMU_HL_F_CHAR))
		return false;
	for (size_t i = fn->ann_first; i < (size_t)fn->ann_first + fn->ann_count; ++i) {
		if (lib->anns[i].arg == 0 && lib->anns[i].kind == EMU_HL_A_STRING)
			return true;
	}
	return false;
}

static uintptr_t intern_string(struct emu_arm64_vm* vm, const char* text)
{
	if (!text)
		return 0;
	const size_t size = strlen(text) + 1;
	pthread_mutex_lock(&lock);
	struct hostlib_string** link = &strings;
	while (*link) {
		struct hostlib_string* entry = *link;
		if (entry->size == size && memcmp(entry->contents, text, size) == 0) {
			if (emu_arm64_vm_owns(vm, entry->guest, size, entry->owner)) {
				const uintptr_t guest = entry->guest;
				pthread_mutex_unlock(&lock);
				return guest;
			}
			emu_arm64_vm_unmap_owned(vm, entry->guest, size, entry->owner);
			*link = entry->next;
			free(entry);
			break;
		}
		link = &entry->next;
	}

	uintptr_t guest = 0;
	struct hostlib_string* entry = NULL;
	if (size <= SIZE_MAX - sizeof(*entry))
		entry = malloc(sizeof(*entry) + size);
	if (entry) {
		const long address = emu_arm64_vm_map_owned(vm, size, text, PROT_READ, &entry->owner);
		if (address >= 0) {
			guest = entry->guest = address;
			entry->size = size;
			memcpy(entry->contents, text, size);
			entry->next = strings;
			strings = entry;
		} else {
			free(entry);
		}
	}
	pthread_mutex_unlock(&lock);
	return guest;
}

// The FFmpeg allocation prototypes use void*, so the signature alone does
// not specify byte counts, pointer indirection or allocation ownership.
static enum hostlib_op ffmpeg_op(const struct emu_hl_library* lib, const struct emu_hl_func* fn)
{
	if (strcmp(lib->name, "ffmpeg") != 0)
		return HOSTLIB_MEM_NONE;
	if (!strcmp(fn->name, "av_malloc") || !strcmp(fn->name, "av_mallocz"))
		return HOSTLIB_MEM_ALLOC;
	if (!strcmp(fn->name, "av_malloc_array") || !strcmp(fn->name, "av_calloc"))
		return HOSTLIB_MEM_ALLOC_ARRAY;
	if (!strcmp(fn->name, "av_free"))
		return HOSTLIB_MEM_FREE;
	if (!strcmp(fn->name, "av_freep"))
		return HOSTLIB_MEM_FREEP;
	if (!strcmp(fn->name, "avio_alloc_context"))
		return HOSTLIB_AVIO_ALLOC;
	if (!strcmp(fn->name, "avio_context_free"))
		return HOSTLIB_AVIO_FREE;
	if (!strcmp(fn->name, "avio_read") || !strcmp(fn->name, "avio_read_partial"))
		return HOSTLIB_AVIO_READ;
	if (!strcmp(fn->name, "avio_seek"))
		return HOSTLIB_AVIO_SEEK;
	if (!strcmp(fn->name, "avio_size"))
		return HOSTLIB_AVIO_SIZE;
	if (!strcmp(fn->name, "avformat_alloc_context"))
		return HOSTLIB_FORMAT_ALLOC;
	if (!strcmp(fn->name, "avformat_free_context"))
		return HOSTLIB_FORMAT_FREE;
	if (!strcmp(fn->name, "avformat_open_input"))
		return HOSTLIB_FORMAT_OPEN;
	if (!strcmp(fn->name, "avformat_find_stream_info"))
		return HOSTLIB_FORMAT_PROBE;
	if (!strcmp(fn->name, "avformat_close_input"))
		return HOSTLIB_FORMAT_CLOSE;
	if (!strcmp(fn->name, "av_packet_side_data_get"))
		return HOSTLIB_PACKET_SIDE_DATA_GET;
	if (!strcmp(fn->name, "avcodec_find_decoder"))
		return HOSTLIB_CODEC_FIND;
	if (!strcmp(fn->name, "avcodec_alloc_context3"))
		return HOSTLIB_CODEC_ALLOC;
	if (!strcmp(fn->name, "avcodec_free_context"))
		return HOSTLIB_CODEC_FREE;
	if (!strcmp(fn->name, "avcodec_parameters_to_context"))
		return HOSTLIB_CODEC_PARAMETERS;
	if (!strcmp(fn->name, "avcodec_open2"))
		return HOSTLIB_CODEC_OPEN;
	if (!strcmp(fn->name, "av_opt_get_array_size"))
		return HOSTLIB_OPT_ARRAY_SIZE;
	if (!strcmp(fn->name, "av_opt_get_array"))
		return HOSTLIB_OPT_ARRAY;
	return HOSTLIB_MEM_NONE;
}

static bool allocate_buffer(struct emu_arm64_vm* vm, struct hostlib_symbol symbol,
	struct darling_emu_arm64_state* state)
{
	const size_t a = state->x[0];
	const size_t b = symbol.memory_op == HOSTLIB_MEM_ALLOC_ARRAY ? state->x[1] : 1;
	if (a && b > SIZE_MAX / a)
		return false;

	// Use the original allocation function for the native block, preserving
	// its zero-size behavior, allocation limits, and alignment.
	struct emu_host_call call = {0};
	emu_host_call_add(&call, false, a);
	if (symbol.memory_op == HOSTLIB_MEM_ALLOC_ARRAY)
		emu_host_call_add(&call, false, b);
	void* native = (void*)(uintptr_t)emu_host_call_run(&call, symbol.target).x0;
	if (!native)
		return false;

	struct hostlib_buffer* entry = malloc(sizeof(*entry));
	if (entry) {
		const size_t bytes = a * b;
		entry->size = bytes ? bytes : 1;
		pthread_mutex_lock(&lock);
		const long address = emu_arm64_vm_map_owned(vm, entry->size, NULL, PROT_READ | PROT_WRITE, &entry->owner);
		if (address >= 0) {
			entry->guest = address;
			entry->host = native;
			entry->io = NULL;
			entry->next = buffers;
			buffers = entry;
			state->x[0] = address;
		}
		pthread_mutex_unlock(&lock);
		if (address >= 0)
			return true;
		free(entry);
	}
	symbol.release(native);
	return false;
}

static int release_buffer(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t argument,
	uintptr_t* fault_address)
{
	pthread_mutex_lock(&lock);
	const bool indirect = symbol.memory_op == HOSTLIB_MEM_FREEP;
	uintptr_t guest = argument;
	if (indirect && !emu_arm64_vm_read(vm, argument, &guest, sizeof(guest), false))
		goto invalid_argument;
	struct hostlib_buffer** link = &buffers;
	while (*link && (*link)->guest != guest)
		link = &(*link)->next;
	struct hostlib_buffer* entry = *link;
	if (guest && (!entry || (entry->io && entry->io->busy))) {
		*fault_address = guest;
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}

	const uintptr_t zero = 0;
	if (indirect && !emu_arm64_vm_write(vm, argument, &zero, sizeof(zero)))
		goto invalid_argument;
	if (entry) {
		const long error = emu_arm64_vm_unmap_owned(vm, entry->guest, entry->size, entry->owner);
		if (error < 0) {
			if (indirect)
				emu_arm64_vm_write(vm, argument, &guest, sizeof(guest));
			pthread_mutex_unlock(&lock);
			return (int)error;
		}
		*link = entry->next;
		if (entry->io) {
			entry->io->buffer = NULL;
			entry->io->native->buffer = NULL;
		}
	}
	pthread_mutex_unlock(&lock);

	void* host = entry ? entry->host : NULL;
	if (indirect)
		((void (*)(void*))symbol.target)(&host);
	else
		((void (*)(void*))symbol.target)(host);
	free(entry);
	return 0;

invalid_argument:
	*fault_address = argument;
	pthread_mutex_unlock(&lock);
	return -EFAULT;
}

static bool layout_matches(const struct emu_hl_library* lib, const char* name, size_t size)
{
	const int id = emu_hl_type_named(lib, name);
	if (id < 0)
		return false;
	const struct emu_hl_type* type = &lib->types[id];
	if (type->size[EMU_HL_ABI_X86_64] != size || lib->darwin_arm64->types[id].size != size)
		return false;
	for (uint32_t i = type->first; i < type->first + type->count; ++i) {
		if (lib->fields[i].offset_bits[EMU_HL_ABI_X86_64] != lib->darwin_arm64->field_offsets[i])
			return false;
	}
	return true;
}

static bool format_library_matches(const struct emu_hl_library* lib, void* dso, bool format)
{
	unsigned (*version)(void) = dlsym(dso, "avformat_version");
	if (!version || version() >> 16 != LIBAVFORMAT_VERSION_MAJOR ||
		!layout_matches(lib, "struct AVIOContext", sizeof(AVIOContext)))
		return false;
	return !format || (layout_matches(lib, "struct AVFormatContext", sizeof(AVFormatContext)) &&
		layout_matches(lib, "struct AVStream", sizeof(AVStream)) &&
		layout_matches(lib, "struct AVCodecParameters", sizeof(AVCodecParameters)) &&
		layout_matches(lib, "struct AVPacketSideData", sizeof(AVPacketSideData)) &&
		layout_matches(lib, "struct AVChannelCustom", sizeof(AVChannelCustom)));
}

static int avio_guest_read(void* opaque, uint8_t* output, int size)
{
	const struct hostlib_io* io = opaque;
	const struct hostlib_io_call* call = io_call;
	if (!call || call->io != io || !call->callback || size <= 0)
		return AVERROR(EIO);
	uint64_t owner;
	const long guest = emu_arm64_vm_map_owned(call->vm, size, NULL, PROT_READ | PROT_WRITE, &owner);
	if (guest < 0)
		return (int)guest;
	const uint64_t args[] = {io->opaque, guest, (uint32_t)size};
	uint64_t result;
	int count = AVERROR(EIO);
	if (call->callback(call->state, io->read, args, &result)) {
		count = (int32_t)result;
		if (count > size || (count > 0 && !emu_arm64_vm_read_owned(call->vm, guest, output, count, owner)))
			count = AVERROR(EFAULT);
	}
	emu_arm64_vm_unmap_owned(call->vm, guest, size, owner);
	return count;
}

static int64_t avio_guest_seek(void* opaque, int64_t offset, int flags)
{
	const struct hostlib_io* io = opaque;
	const struct hostlib_io_call* call = io_call;
	const uint64_t args[] = {io->opaque, (uint64_t)offset, (uint32_t)flags};
	uint64_t result;
	return call && call->io == io && call->callback && call->callback(call->state, io->seek, args, &result) ?
		(int64_t)result : AVERROR(EIO);
}

static uint8_t* avio_guest_buffer_position(const struct hostlib_buffer* buffer, const void* native)
{
	const uintptr_t offset = (uintptr_t)native - (uintptr_t)buffer->host;
	return offset <= buffer->size ? (uint8_t*)(buffer->guest + offset) : NULL;
}

// libavformat owns the storage changes while an AVIO operation is running.
static bool avio_sync_context(struct emu_arm64_vm* vm, struct hostlib_io* io)
{
	const AVIOContext* native = io->native;
	struct hostlib_buffer* buffer = io->buffer;
	if (!buffer || native->buffer_size <= 0 || !native->buffer)
		return false;
	const size_t size = (size_t)native->buffer_size;
	const bool replaced = buffer->host != native->buffer;
	// FFmpeg can free the old allocation before returning. Publish its
	// current native address even when creating a replacement mirror fails.
	buffer->host = native->buffer;
	if (replaced || size > buffer->size) {
		uint64_t owner;
		const long address = emu_arm64_vm_map_owned(vm, size, NULL, PROT_READ | PROT_WRITE, &owner);
		if (address < 0)
			return false;
		if (emu_arm64_vm_unmap_owned(vm, buffer->guest, buffer->size, buffer->owner) < 0) {
			emu_arm64_vm_unmap_owned(vm, address, size, owner);
			return false;
		}
		buffer->guest = address;
		buffer->owner = owner;
		buffer->size = size;
	}
	const uintptr_t initialized = (uintptr_t)native->buf_end - (uintptr_t)native->buffer;
	if (initialized && initialized <= size &&
		!emu_arm64_vm_write_owned(vm, buffer->guest, native->buffer, initialized, buffer->owner))
		return false;

	AVIOContext view = {0};
	view.buffer = (void*)buffer->guest;
	view.buffer_size = native->buffer_size;
	view.buf_ptr = avio_guest_buffer_position(buffer, native->buf_ptr);
	view.buf_end = avio_guest_buffer_position(buffer, native->buf_end);
	view.buf_ptr_max = avio_guest_buffer_position(buffer, native->buf_ptr_max);
	view.opaque = (void*)io->opaque;
	view.read_packet = (int (*)(void*, uint8_t*, int))io->read;
	view.seek = (int64_t (*)(void*, int64_t, int))io->seek;
	view.pos = native->pos;
	view.eof_reached = native->eof_reached;
	view.error = native->error;
	view.max_packet_size = native->max_packet_size;
	view.min_packet_size = native->min_packet_size;
	view.seekable = native->seekable;
	view.direct = native->direct;
	view.bytes_read = native->bytes_read;
	view.bytes_written = native->bytes_written;
	return emu_arm64_vm_write_owned(vm, io->guest, &view, sizeof(view), io->owner);
}

static uintptr_t avio_allocate(struct emu_arm64_vm* vm, struct hostlib_symbol symbol,
	const struct darling_emu_arm64_state* state)
{
	const uint64_t* x = state->x;
	const int size = (int32_t)x[1];
	if (size <= 0 || x[2] || x[5])
		return 0;

	struct hostlib_io* io = calloc(1, sizeof(*io));
	if (!io)
		return 0;
	io->opaque = x[3];
	io->read = x[4];
	io->seek = x[6];

	pthread_mutex_lock(&lock);
	struct hostlib_buffer* buf = buffers;
	while (buf && buf->guest != x[0])
		buf = buf->next;
	long address = -EINVAL;
	if (buf && !buf->io && (size_t)size <= buf->size &&
		emu_arm64_vm_read_owned(vm, buf->guest, buf->host, size, buf->owner))
		address = emu_arm64_vm_map_owned(vm, sizeof(AVIOContext), NULL, PROT_READ | PROT_WRITE, &io->owner);
	if (address >= 0) {
		io->guest = address;
		io->buffer = buf;
		AVIOContext* (*allocate)(uint8_t*, int, int, void*, int (*)(void*, uint8_t*, int),
			int (*)(void*, const uint8_t*, int), int64_t (*)(void*, int64_t, int)) = (void*)symbol.target;
		io->native = allocate(buf->host, size, 0, io, io->read ? avio_guest_read : NULL, NULL,
			io->seek ? avio_guest_seek : NULL);
		if (io->native && avio_sync_context(vm, io)) {
			buf->io = io;
			io->next = io_contexts;
			io_contexts = io;
			pthread_mutex_unlock(&lock);
			return address;
		}
		if (io->native)
			symbol.avio_free(&io->native);
		emu_arm64_vm_unmap_owned(vm, address, sizeof(AVIOContext), io->owner);
	}
	pthread_mutex_unlock(&lock);
	free(io);
	return 0;
}

static int avio_release(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t argument)
{
	uintptr_t address;
	pthread_mutex_lock(&lock);
	if (!emu_arm64_vm_read(vm, argument, &address, sizeof(address), false)) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	struct hostlib_io** link = &io_contexts;
	while (*link && (*link)->guest != address)
		link = &(*link)->next;
	struct hostlib_io* io = *link;
	const uintptr_t zero = 0;
	if ((address && (!io || io->busy || io->format)) || !emu_arm64_vm_write(vm, argument, &zero, sizeof(zero))) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	if (io) {
		if (io->buffer)
			io->buffer->io = NULL;
		*link = io->next;
		emu_arm64_vm_unmap_owned(vm, io->guest, sizeof(AVIOContext), io->owner);
	}
	pthread_mutex_unlock(&lock);
	if (io) {
		((void (*)(AVIOContext**))symbol.target)(&io->native);
		free(io);
	}
	return 0;
}

static int avio_operation(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, struct darling_emu_arm64_state* state,
	uintptr_t* fault_address, emu_arm64_hostlib_callback callback)
{
	pthread_mutex_lock(&lock);
	struct hostlib_io* io = io_contexts;
	while (io && io->guest != state->x[0])
		io = io->next;
	if (!io || !io->buffer || io->busy ||
		!emu_arm64_vm_owns(vm, io->guest, sizeof(AVIOContext), io->owner)) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	io->busy = true;
	pthread_mutex_unlock(&lock);

	const struct hostlib_io_call call = {vm, state, callback, io};
	const struct hostlib_io_call* previous = io_call;
	io_call = &call;
	const uint64_t* x = state->x;
	int64_t result;
	int error = 0;
	switch (symbol.memory_op) {
	case HOSTLIB_AVIO_READ: {
		const int size = (int32_t)x[2];
		// avio_read uses its output as a native buffer and may pass it to the callback.
		uint8_t* output = size > 0 ? malloc(size) : NULL;
		if (size <= 0 || !output) {
			result = size < 0 ? AVERROR(EINVAL) : size == 0 ? 0 : AVERROR(ENOMEM);
		} else {
			result = ((int (*)(AVIOContext*, uint8_t*, int))symbol.target)(io->native, output, size);
			if (result > size || (result > 0 && !emu_arm64_vm_write(vm, x[1], output, result))) {
				*fault_address = x[1];
				error = -EFAULT;
			}
			free(output);
		}
		break;
	}
	case HOSTLIB_AVIO_SEEK:
		result = ((int64_t (*)(AVIOContext*, int64_t, int))symbol.target)(io->native, x[1], (int32_t)x[2]);
		break;
	default:
		result = ((int64_t (*)(AVIOContext*))symbol.target)(io->native);
		break;
	}
	io_call = previous;

	pthread_mutex_lock(&lock);
	if (!avio_sync_context(vm, io) && !error) {
		*fault_address = io->guest;
		error = -EFAULT;
	}
	io->busy = false;
	pthread_mutex_unlock(&lock);
	state->x[0] = result;
	return error;
}

struct stream_view {
	AVStream stream;
	AVCodecParameters codec;
};

static bool map_snapshot(struct emu_arm64_vm* vm, size_t size, struct hostlib_mapping* mapping)
{
	if (!size)
		return true;
	const long result = emu_arm64_vm_map_owned(vm, size, NULL, PROT_READ | PROT_WRITE, &mapping->owner);
	if (result < 0)
		return false;
	mapping->address = result;
	mapping->size = size;
	return true;
}

static void unmap_snapshot(struct emu_arm64_vm* vm, struct hostlib_mapping mapping)
{
	if (mapping.address)
		emu_arm64_vm_unmap_owned(vm, mapping.address, mapping.size, mapping.owner);
}

static void format_release_views(struct emu_arm64_vm* vm, struct hostlib_format* format)
{
	unmap_snapshot(vm, format->streams);
	unmap_snapshot(vm, format->payload);
	emu_arm64_vm_unmap_owned(vm, format->guest, sizeof(AVFormatContext), format->owner);
}

struct codec_payload {
	uint8_t* bytes;
	size_t size;
	uintptr_t guest;
};

static bool payload_item(struct codec_payload* payload, size_t count, size_t size, size_t align, size_t* offset)
{
	const size_t padding = -payload->size & (align - 1);
	if (padding > SIZE_MAX - payload->size || count > (SIZE_MAX - payload->size - padding) / size)
		return false;
	*offset = payload->size + padding;
	payload->size = *offset + count * size;
	return true;
}

// The first pass sizes the arena. The second pass copies data and substitutes
// guest addresses in the codec parameters, side-data entries and channel map.
static bool project_codec(struct codec_payload* payload, const AVCodecParameters* source, AVCodecParameters* guest)
{
	const size_t extra = source->extradata_size > 0 ? (size_t)source->extradata_size : 0;
	const size_t entries = source->nb_coded_side_data > 0 ? (size_t)source->nb_coded_side_data : 0;
	const size_t channels = source->ch_layout.order == AV_CHANNEL_ORDER_CUSTOM && source->ch_layout.nb_channels > 0 ?
		(size_t)source->ch_layout.nb_channels : 0;
	if ((extra && !source->extradata) || (entries && !source->coded_side_data) ||
		(channels && !source->ch_layout.u.map))
		return false;
	size_t extra_offset, entries_offset, channels_offset;
	if (!payload_item(payload, extra ? extra + AV_INPUT_BUFFER_PADDING_SIZE : 0, 1, 1, &extra_offset) ||
		!payload_item(payload, entries, sizeof(AVPacketSideData), _Alignof(AVPacketSideData), &entries_offset) ||
		!payload_item(payload, channels, sizeof(AVChannelCustom), _Alignof(AVChannelCustom), &channels_offset))
		return false;
	if (guest) {
		*guest = *source;
		guest->extradata = extra ? (void*)(payload->guest + extra_offset) : NULL;
		guest->coded_side_data = entries ? (void*)(payload->guest + entries_offset) : NULL;
		guest->ch_layout.opaque = NULL;
		if (guest->ch_layout.order == AV_CHANNEL_ORDER_CUSTOM)
			guest->ch_layout.u.map = channels ? (void*)(payload->guest + channels_offset) : NULL;
		if (extra)
			memcpy(payload->bytes + extra_offset, source->extradata, extra);
		if (channels) {
			AVChannelCustom* map = (void*)(payload->bytes + channels_offset);
			for (size_t i = 0; i < channels; ++i) {
				map[i].id = source->ch_layout.u.map[i].id;
				memcpy(map[i].name, source->ch_layout.u.map[i].name, sizeof(map[i].name));
			}
		}
	}
	for (size_t i = 0; i < entries; ++i) {
		const AVPacketSideData* side = &source->coded_side_data[i];
		size_t data_offset;
		if ((side->size && !side->data) || !payload_item(payload, side->size, 1, 8, &data_offset))
			return false;
		if (guest) {
			AVPacketSideData* result = (void*)(payload->bytes + entries_offset);
			result[i].type = side->type;
			result[i].size = side->size;
			if (side->size) {
				result[i].data = (void*)(payload->guest + data_offset);
				memcpy(payload->bytes + data_offset, side->data, side->size);
			}
		}
	}
	return true;
}

static bool format_sync_streams(struct emu_arm64_vm* vm, struct hostlib_format* format)
{
	const size_t count = format->native->nb_streams;
	if (!count) {
		unmap_snapshot(vm, format->streams);
		unmap_snapshot(vm, format->payload);
		format->streams = (struct hostlib_mapping){0};
		format->payload = (struct hostlib_mapping){0};
		return true;
	}
	const size_t item_size = sizeof(AVStream*) + sizeof(struct stream_view);
	if (count > SIZE_MAX / item_size)
		return false;
	const size_t size = count * item_size;
	struct codec_payload payload = {0};
	for (size_t i = 0; i < count; ++i) {
		const AVCodecParameters* codec = format->native->streams[i]->codecpar;
		if (codec && !project_codec(&payload, codec, NULL))
			return false;
	}

	bool result = false;
	struct hostlib_mapping data = {0};
	struct hostlib_mapping streams = format->streams;
	const bool replace_streams = streams.size != size;
	void* contents = calloc(1, size);
	uint8_t* payload_bytes = payload.size ? calloc(1, payload.size) : NULL;
	if (!contents || (payload.size && !payload_bytes) || !map_snapshot(vm, payload.size, &data))
		goto finish;
	payload = (struct codec_payload){.bytes = payload_bytes, .guest = data.address};
	if (replace_streams && !map_snapshot(vm, size, &streams))
		goto finish;

	AVStream** pointers = contents;
	struct stream_view* view = (void*)(pointers + count);
	for (size_t i = 0; i < count; ++i) {
		const AVStream* stream = format->native->streams[i];
		const uintptr_t address = streams.address + count * sizeof(*pointers) + i * sizeof(*view);
		pointers[i] = (void*)address;
		view[i].stream = (AVStream){
			.index = stream->index,
			.id = stream->id,
			.time_base = stream->time_base,
			.start_time = stream->start_time,
			.duration = stream->duration,
			.nb_frames = stream->nb_frames,
			.disposition = stream->disposition,
			.discard = stream->discard,
			.sample_aspect_ratio = stream->sample_aspect_ratio,
			.avg_frame_rate = stream->avg_frame_rate,
			.event_flags = stream->event_flags,
			.r_frame_rate = stream->r_frame_rate,
			.pts_wrap_bits = stream->pts_wrap_bits,
		};
		if (!stream->codecpar)
			continue;
		view[i].stream.codecpar = (void*)(address + offsetof(struct stream_view, codec));
		if (!project_codec(&payload, stream->codecpar, &view[i].codec))
			goto finish;
	}
	if ((data.size && !emu_arm64_vm_write_owned(vm, data.address, payload.bytes, data.size, data.owner)) ||
		!emu_arm64_vm_write_owned(vm, streams.address, contents, size, streams.owner))
		goto finish;

	if (replace_streams)
		unmap_snapshot(vm, format->streams);
	unmap_snapshot(vm, format->payload);
	format->streams = streams;
	format->payload = data;
	result = true;

finish:
	if (!result) {
		if (replace_streams && streams.address != format->streams.address)
			unmap_snapshot(vm, streams);
		unmap_snapshot(vm, data);
	}
	free(payload_bytes);
	free(contents);
	return result;
}

static bool format_sync_context(struct emu_arm64_vm* vm, struct hostlib_format* format)
{
	const AVFormatContext* native = format->native;
	if (!format_sync_streams(vm, format))
		return false;
	const AVFormatContext view = {
		.pb = format->io ? (void*)format->io->guest : NULL,
		.ctx_flags = native->ctx_flags,
		.nb_streams = native->nb_streams,
		.streams = native->nb_streams ? (void*)format->streams.address : NULL,
		.start_time = native->start_time,
		.duration = native->duration,
		.bit_rate = native->bit_rate,
		.flags = native->flags,
		.probesize = native->probesize,
		.max_analyze_duration = native->max_analyze_duration,
		.probe_score = native->probe_score,
	};
	return emu_arm64_vm_write_owned(vm, format->guest, &view, sizeof(view), format->owner);
}

static uintptr_t format_allocate(struct emu_arm64_vm* vm, struct hostlib_symbol symbol)
{
	struct hostlib_format* format = calloc(1, sizeof(*format));
	if (!format)
		return 0;
	format->native = ((AVFormatContext* (*)(void))symbol.target)();
	if (!format->native) {
		free(format);
		return 0;
	}
	pthread_mutex_lock(&lock);
	const long address = emu_arm64_vm_map_owned(vm, sizeof(AVFormatContext), NULL, PROT_READ | PROT_WRITE,
		&format->owner);
	if (address >= 0) {
		format->guest = address;
		if (format_sync_context(vm, format)) {
			format->next = formats;
			formats = format;
			pthread_mutex_unlock(&lock);
			return address;
		}
		format_release_views(vm, format);
	}
	pthread_mutex_unlock(&lock);
	symbol.format_free(format->native);
	free(format);
	return 0;
}

static int format_release(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t argument)
{
	const bool indirect = symbol.memory_op == HOSTLIB_FORMAT_CLOSE;
	uintptr_t guest = argument;
	pthread_mutex_lock(&lock);
	if (indirect && !emu_arm64_vm_read(vm, argument, &guest, sizeof(guest), false)) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	struct hostlib_format** link = &formats;
	while (*link && (*link)->guest != guest)
		link = &(*link)->next;
	struct hostlib_format* format = *link;
	const uintptr_t zero = 0;
	if ((guest && (!format || format->busy || (format->io && format->io->busy))) ||
		(indirect && !emu_arm64_vm_write(vm, argument, &zero, sizeof(zero)))) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	if (format) {
		if (format->io)
			format->io->busy = true;
		*link = format->next;
		format_release_views(vm, format);
	}
	pthread_mutex_unlock(&lock);
	if (format) {
		if (indirect)
			((void (*)(AVFormatContext**))symbol.target)(&format->native);
		else
			((void (*)(AVFormatContext*))symbol.target)(format->native);
		if (format->io) {
			pthread_mutex_lock(&lock);
			format->io->format = NULL;
			format->io->busy = false;
			pthread_mutex_unlock(&lock);
		}
		free(format);
	}
	return 0;
}

static void format_detach(struct emu_arm64_vm* vm, struct hostlib_format* format)
{
	struct hostlib_format** link = &formats;
	while (*link != format)
		link = &(*link)->next;
	*link = format->next;
	format_release_views(vm, format);
	free(format);
}

static int format_operation(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, struct darling_emu_arm64_state* state,
	uintptr_t* fault_address, emu_arm64_hostlib_callback callback)
{
	const uint64_t* x = state->x;
	const bool open = symbol.memory_op == HOSTLIB_FORMAT_OPEN;
	uintptr_t guest = x[0];
	char path[PATH_MAX];
	if (open && (!emu_arm64_vm_read(vm, x[0], &guest, sizeof(guest), false) ||
		!emu_arm64_vm_access(vm, x[0], sizeof(guest), PROT_WRITE)))
		return -EFAULT;
	if (open && x[1] && emu_arm64_vm_read_string(vm, x[1], path, sizeof(path)) != 0) {
		*fault_address = x[1];
		return -EFAULT;
	}
	if ((open && (!guest || x[2] || x[3])) || (!open && x[1])) {
		state->x[0] = (uint32_t)AVERROR(ENOSYS);
		return 0;
	}

	pthread_mutex_lock(&lock);
	struct hostlib_format* format = formats;
	while (format && format->guest != guest)
		format = format->next;
	AVFormatContext view;
	if (!format || format->busy || !emu_arm64_vm_read_owned(vm, guest, &view, sizeof(view), format->owner)) {
		pthread_mutex_unlock(&lock);
		*fault_address = guest;
		return -EFAULT;
	}
	struct hostlib_io* io = io_contexts;
	while (io && io->guest != (uintptr_t)view.pb)
		io = io->next;
	if (!io || !io->buffer || io->busy || (open && (io->format || format->io)) ||
		(!open && io != format->io)) {
		pthread_mutex_unlock(&lock);
		state->x[0] = (uint32_t)AVERROR(ENOSYS);
		return 0;
	}
	format->io = io;
	io->format = format;
	format->native->pb = io->native;
	format->native->flags = view.flags | AVFMT_FLAG_CUSTOM_IO;
	format->native->probesize = view.probesize;
	format->native->max_analyze_duration = view.max_analyze_duration;
	format->busy = io->busy = true;
	pthread_mutex_unlock(&lock);

	const struct hostlib_io_call call = {vm, state, callback, io};
	const struct hostlib_io_call* previous = io_call;
	io_call = &call;
	int result;
	if (open) {
		int (*fn)(AVFormatContext**, const char*, const AVInputFormat*, AVDictionary**) = (void*)symbol.target;
		result = fn(&format->native, x[1] ? path : NULL, NULL, NULL);
	} else {
		int (*fn)(AVFormatContext*, AVDictionary**) = (void*)symbol.target;
		result = fn(format->native, NULL);
	}
	io_call = previous;

	pthread_mutex_lock(&lock);
	int error = 0;
	if (!avio_sync_context(vm, io)) {
		*fault_address = io->guest;
		error = -EFAULT;
	}
	io->busy = false;
	if (!format->native) {
		io->format = NULL;
		format_detach(vm, format);
		const uintptr_t zero = 0;
		if (!emu_arm64_vm_write(vm, x[0], &zero, sizeof(zero))) {
			*fault_address = x[0];
			error = -EFAULT;
		}
	} else {
		if (!format_sync_context(vm, format)) {
			*fault_address = guest;
			error = -EFAULT;
		}
		format->busy = false;
	}
	pthread_mutex_unlock(&lock);
	state->x[0] = (uint32_t)result;
	return error;
}

static int packet_side_data_get(struct emu_arm64_vm* vm, struct hostlib_symbol symbol,
	struct darling_emu_arm64_state* state, uintptr_t* fault_address)
{
	const uintptr_t guest = state->x[0];
	const int count = (int32_t)state->x[1];
	const enum AVPacketSideDataType type = (int32_t)state->x[2];
	state->x[0] = 0;
	if (count <= 0)
		return 0;
	const size_t size = (size_t)count * sizeof(AVPacketSideData);
	if (!emu_arm64_vm_access(vm, guest, size, PROT_READ)) {
		*fault_address = guest;
		return -EFAULT;
	}
	AVPacketSideData* entries = malloc(size);
	if (!entries)
		return 0;
	if (!emu_arm64_vm_read(vm, guest, entries, size, false)) {
		*fault_address = guest;
		free(entries);
		return -EFAULT;
	}
	for (int i = 0; i < count; ++i)
		entries[i].data = NULL;
	const AVPacketSideData* (*get)(const AVPacketSideData*, int, enum AVPacketSideDataType) = (void*)symbol.target;
	const AVPacketSideData* result = get(entries, count, type);
	if (result)
		state->x[0] = guest + (result - entries) * sizeof(*entries);
	free(entries);
	return 0;
}

static uintptr_t codec_find(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, enum AVCodecID id)
{
	const AVCodec* native = ((const AVCodec* (*)(enum AVCodecID))symbol.target)(id);
	if (!native)
		return 0;
	pthread_mutex_lock(&lock);
	struct hostlib_codec* codec = codecs;
	while (codec && codec->native != native)
		codec = codec->next;
	if (codec && emu_arm64_vm_owns(vm, codec->guest, 1, codec->owner)) {
		const uintptr_t guest = codec->guest;
		pthread_mutex_unlock(&lock);
		return guest;
	}

	bool added = false;
	if (!codec) {
		codec = malloc(sizeof(*codec));
		added = true;
	}
	long address = -ENOMEM;
	if (codec) {
		uint64_t owner;
		address = emu_arm64_vm_map_owned(vm, 1, NULL, PROT_NONE, &owner);
		if (address >= 0) {
			if (added) {
				codec->next = codecs;
				codec->native = native;
				codecs = codec;
			}
			codec->guest = address;
			codec->owner = owner;
		} else if (added) {
			free(codec);
		}
	}
	const uintptr_t guest = address >= 0 ? address : 0;
	pthread_mutex_unlock(&lock);
	return guest;
}

// The decoder and descriptor are opaque while the bridge only supports
// passing them to FFmpeg functions. Guest addresses never contain host data.
static const AVCodec* codec_at(struct emu_arm64_vm* vm, uintptr_t guest)
{
	const struct hostlib_codec* codec = codecs;
	while (codec && codec->guest != guest)
		codec = codec->next;
	return codec && emu_arm64_vm_owns(vm, codec->guest, 1, codec->owner) ? codec->native : NULL;
}

static struct hostlib_decoder** decoder_at(uintptr_t guest)
{
	struct hostlib_decoder** link = &decoders;
	while (*link && (*link)->guest != guest)
		link = &(*link)->next;
	return link;
}

static AVCodecContext* decoder_native(struct emu_arm64_vm* vm, uintptr_t guest)
{
	const struct hostlib_decoder* decoder = *decoder_at(guest);
	return decoder && emu_arm64_vm_owns(vm, guest, 1, decoder->owner) ? decoder->native : NULL;
}

static uintptr_t codec_allocate(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t guest)
{
	pthread_mutex_lock(&lock);
	const AVCodec* codec = codec_at(vm, guest);
	if (guest && !codec) {
		pthread_mutex_unlock(&lock);
		return 0;
	}
	struct hostlib_decoder* decoder = malloc(sizeof(*decoder));
	if (!decoder) {
		pthread_mutex_unlock(&lock);
		return 0;
	}
	decoder->native = ((AVCodecContext* (*)(const AVCodec*))symbol.target)(codec);
	const long address = decoder->native ? emu_arm64_vm_map_owned(vm, 1, NULL, PROT_NONE, &decoder->owner) : -ENOMEM;
	if (address >= 0) {
		decoder->guest = address;
		decoder->next = decoders;
		decoders = decoder;
	} else {
		symbol.codec_free(&decoder->native);
		free(decoder);
	}
	pthread_mutex_unlock(&lock);
	return address >= 0 ? address : 0;
}

static int codec_release(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t argument)
{
	uintptr_t guest;
	pthread_mutex_lock(&lock);
	if (!emu_arm64_vm_read(vm, argument, &guest, sizeof(guest), false)) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	struct hostlib_decoder** link = decoder_at(guest);
	struct hostlib_decoder* decoder = *link;
	const uintptr_t zero = 0;
	if ((guest && !decoder) || !emu_arm64_vm_write(vm, argument, &zero, sizeof(zero))) {
		pthread_mutex_unlock(&lock);
		return -EFAULT;
	}
	if (decoder) {
		*link = decoder->next;
		emu_arm64_vm_unmap_owned(vm, decoder->guest, 1, decoder->owner);
	}
	pthread_mutex_unlock(&lock);
	if (decoder) {
		((void (*)(AVCodecContext**))symbol.target)(&decoder->native);
		free(decoder);
	}
	return 0;
}

static const AVCodecParameters* codec_parameters_at(struct emu_arm64_vm* vm, uintptr_t guest)
{
	for (const struct hostlib_format* format = formats; format; format = format->next) {
		if (format->busy || !format->streams.address)
			continue;
		const size_t count = format->native->nb_streams;
		const uintptr_t base = format->streams.address + count * sizeof(AVStream*) + offsetof(struct stream_view, codec);
		const uintptr_t offset = guest - base;
		if (offset % sizeof(struct stream_view) || offset / sizeof(struct stream_view) >= count ||
			!emu_arm64_vm_owns(vm, guest, sizeof(AVCodecParameters), format->streams.owner))
			continue;
		return format->native->streams[offset / sizeof(struct stream_view)]->codecpar;
	}
	return NULL;
}

static int codec_parameters(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t decoder, uintptr_t guest)
{
	pthread_mutex_lock(&lock);
	AVCodecContext* context = decoder_native(vm, decoder);
	const AVCodecParameters* parameters = codec_parameters_at(vm, guest);
	int (*copy)(AVCodecContext*, const AVCodecParameters*) = (void*)symbol.target;
	const int result = context && parameters ? copy(context, parameters) : AVERROR(EINVAL);
	pthread_mutex_unlock(&lock);
	return result;
}

static int codec_open(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, uintptr_t decoder, uintptr_t guest, uintptr_t options)
{
	if (options)
		return AVERROR(ENOSYS);
	pthread_mutex_lock(&lock);
	AVCodecContext* context = decoder_native(vm, decoder);
	const AVCodec* codec = codec_at(vm, guest);
	int (*open)(AVCodecContext*, const AVCodec*, AVDictionary**) = (void*)symbol.target;
	const int result = context && (!guest || codec) ? open(context, codec, NULL) : AVERROR(EINVAL);
	pthread_mutex_unlock(&lock);
	return result;
}

static size_t option_array_item(unsigned type)
{
	switch (type) {
	case AV_OPT_TYPE_FLAGS:
	case AV_OPT_TYPE_BOOL:
	case AV_OPT_TYPE_INT:
#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(59, 39, 100)
	case AV_OPT_TYPE_UINT:
#endif
		return sizeof(int);
	case AV_OPT_TYPE_INT64:
	case AV_OPT_TYPE_UINT64:
	case AV_OPT_TYPE_DURATION:
		return sizeof(uint64_t);
	case AV_OPT_TYPE_FLOAT:
		return sizeof(float);
	case AV_OPT_TYPE_DOUBLE:
		return sizeof(double);
	case AV_OPT_TYPE_RATIONAL:
	case AV_OPT_TYPE_VIDEO_RATE:
		return sizeof(AVRational);
	default:
		return 0;
	}
}

static int codec_read_option(struct emu_arm64_vm* vm, struct hostlib_symbol symbol, const uint64_t* x)
{
	char name[256];
	const int read = emu_arm64_vm_read_string(vm, x[1], name, sizeof(name));
	if (read < 0)
		return read;
	const bool size_only = symbol.memory_op == HOSTLIB_OPT_ARRAY_SIZE;
	const unsigned count = size_only ? 1 : (uint32_t)x[4];
	const unsigned type = size_only ? 0 : (uint32_t)x[5];
	const size_t item_size = size_only ? sizeof(unsigned) : option_array_item(type);
	if (!item_size)
		return AVERROR(ENOSYS);
	if (count > SIZE_MAX / item_size)
		return AVERROR(EOVERFLOW);
	const size_t bytes = count * item_size;
	const uintptr_t output = size_only ? x[3] : x[6];
	if (!emu_arm64_vm_access(vm, output, bytes, PROT_WRITE))
		return AVERROR(EFAULT);
	void* values = calloc(1, bytes ? bytes : 1);
	if (!values)
		return AVERROR(ENOMEM);

	pthread_mutex_lock(&lock);
	AVCodecContext* context = decoder_native(vm, x[0]);
	int result = AVERROR(EINVAL);
	if (context && size_only) {
		int (*get)(void*, const char*, int, unsigned*) = (void*)symbol.target;
		result = get(context, name, (int32_t)x[2], values);
	} else if (context) {
		int (*get)(void*, const char*, int, unsigned, unsigned, enum AVOptionType, void*) = (void*)symbol.target;
		result = get(context, name, (int32_t)x[2], (uint32_t)x[3], count, type, values);
	}
	pthread_mutex_unlock(&lock);
	if (result >= 0 && !emu_arm64_vm_write(vm, output, values, bytes))
		result = AVERROR(EFAULT);
	free(values);
	return result;
}

static bool signature_supported(const struct emu_hl_library* lib, const struct emu_hl_func* fn)
{
	const struct emu_hl_type* t = &lib->types[fn->type];
	if (lib->darwin_arm64->unsupported_functions[fn - lib->funcs] ||
		(t->flags & EMU_HL_F_VARIADIC) || t->count > EMU_HOST_CALL_MAX_ARGS)
		return false;
	if (lib->types[t->ref].kind != EMU_HL_VOID && !value_supported(lib, t->ref) && !returns_string(lib, fn))
		return false;
	for (uint32_t i = 0; i < t->count; ++i) {
		if (!value_supported(lib, lib->params[t->first + i]))
			return false;
	}
	return true;
}

static bool allocate_stubs(struct emu_arm64_vm* vm)
{
	const size_t size = sizeof(*stubs) * DARLING_EMU_DLSYM_MAX_SLOTS;
	const long start = emu_arm64_vm_map(vm, 0, size, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (start < 0)
		return false;
	hostlib_stub* code = (void*)(uintptr_t)start;
	for (size_t i = 0; i < DARLING_EMU_DLSYM_MAX_SLOTS; ++i)
		emu_arm64_write_call_stub(code[i], DARLING_EMU_DLSYM_SYSCALL_BASE + i);
	if (emu_arm64_vm_protect(vm, start, size, PROT_READ | PROT_EXEC) < 0) {
		emu_arm64_vm_unmap(vm, start, size);
		return false;
	}
	stubs = code;
	return true;
}

static uintptr_t lookup_symbol(struct emu_arm64_vm* vm, uintptr_t token, uintptr_t address)
{
	char name[256];
	if (emu_arm64_vm_read_string(vm, address, name, sizeof(name)) != 0)
		return 0;
	pthread_mutex_lock(&lock);
	const struct hostlib_handle handle = token && token <= library_count ?
		libraries[token - 1] : (struct hostlib_handle){0};
	pthread_mutex_unlock(&lock);
	if (!handle.dso)
		return 0;

	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* function = emu_hl_find(name, &lib);
	if (!function || lib != handle.description)
		return 0;
	const enum hostlib_op op = ffmpeg_op(lib, function);
	if (op == HOSTLIB_MEM_NONE && !signature_supported(lib, function))
		return 0;
	const void* target = dlsym(handle.dso, name);
	if (!target)
		return 0;
	void (*release)(void*) = NULL;
	void (*avio_free)(AVIOContext**) = NULL;
	void (*format_free)(AVFormatContext*) = NULL;
	void (*codec_free)(AVCodecContext**) = NULL;
	if (op >= HOSTLIB_AVIO_ALLOC && op <= HOSTLIB_FORMAT_CLOSE &&
		!format_library_matches(lib, handle.dso, op >= HOSTLIB_FORMAT_ALLOC))
		return 0;
	if (op >= HOSTLIB_PACKET_SIDE_DATA_GET && op <= HOSTLIB_CODEC_OPEN) {
		unsigned (*version)(void) = dlsym(handle.dso, "avcodec_version");
		if (!version || version() >> 16 != LIBAVCODEC_VERSION_MAJOR)
			return 0;
	}
	if (op == HOSTLIB_PACKET_SIDE_DATA_GET && !layout_matches(lib, "struct AVPacketSideData", sizeof(AVPacketSideData)))
		return 0;
	if (op == HOSTLIB_CODEC_ALLOC) {
		codec_free = dlsym(handle.dso, "avcodec_free_context");
		if (!codec_free)
			return 0;
	}
	if (op == HOSTLIB_OPT_ARRAY || op == HOSTLIB_OPT_ARRAY_SIZE) {
		unsigned (*version)(void) = dlsym(handle.dso, "avutil_version");
		if (!version || version() >> 16 != LIBAVUTIL_VERSION_MAJOR)
			return 0;
	}
	if (op == HOSTLIB_FORMAT_ALLOC) {
		format_free = dlsym(handle.dso, "avformat_free_context");
		if (!format_free)
			return 0;
	}
	if (op == HOSTLIB_AVIO_ALLOC) {
		avio_free = dlsym(handle.dso, "avio_context_free");
		if (!avio_free)
			return 0;
	}
	if (op == HOSTLIB_MEM_ALLOC || op == HOSTLIB_MEM_ALLOC_ARRAY) {
		release = (void (*)(void*))dlsym(handle.dso, "av_free");
		if (!release)
			return 0;
	}

	pthread_mutex_lock(&lock);
	size_t i = 0;
	for (; i < symbol_count; ++i) {
		if (symbols[i].target == target && symbols[i].function == function)
			break;
	}
	if (i == symbol_count && i < DARLING_EMU_DLSYM_MAX_SLOTS && (stubs || allocate_stubs(vm)))
		symbols[symbol_count++] = (struct hostlib_symbol){ target, lib, function, op, release, avio_free, format_free, codec_free };
	const uintptr_t stub = i < symbol_count ? (uintptr_t)stubs[i] : 0;
	pthread_mutex_unlock(&lock);
	return stub;
}

uintptr_t emu_arm64_hostlib_symbol(struct emu_arm64_vm* vm, uintptr_t token, uintptr_t address)
{
	const uintptr_t stub = lookup_symbol(vm, token, address);
	if (!stub) {
		char name[256];
		if (emu_arm64_vm_read_string(vm, address, name, sizeof(name)) != 0)
			set_error("invalid symbol name");
		else
			set_error("%s: symbol not found or not available to ARM64 programs", name);
	}
	return stub;
}

uintptr_t emu_arm64_hostlib_error(struct emu_arm64_vm* vm)
{
	if (!last_error[0])
		return 0;
	const uintptr_t message = intern_string(vm, last_error);
	last_error[0] = '\0';
	return message;
}

static uint64_t value_bits(uint64_t bits, unsigned size, bool is_signed)
{
	const unsigned shift = 64 - 8 * size;
	return is_signed ? (uint64_t)((int64_t)(bits << shift) >> shift) : (bits << shift) >> shift;
}

static int invoke(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state, struct hostlib_symbol symbol,
	uintptr_t* fault_address)
{
	const struct emu_hl_library* lib = symbol.library;
	const struct emu_hl_type* fn = &lib->types[symbol.function->type];
	const struct emu_hl_type_layout* layouts = lib->darwin_arm64->types;
	struct emu_host_call call = {0};
	unsigned gp = 0, fp = 0;
	size_t stack = 0;
	for (uint32_t i = 0; i < fn->count; ++i) {
		const uint16_t index = lib->params[fn->first + i];
		const struct emu_hl_type_layout arg = layouts[index];
		const bool floating = lib->types[index].kind == EMU_HL_FLOAT;
		uint64_t bits = 0;
		if (floating && fp < 8)
			bits = state->v[fp++][0];
		else if (!floating && gp < 8)
			bits = state->x[gp++];
		else {
			stack = (stack + arg.align - 1) & ~(size_t)(arg.align - 1);
			if (stack > UINTPTR_MAX - state->sp) {
				*fault_address = state->sp;
				return -EFAULT;
			}
			const uintptr_t address = state->sp + stack;
			if (!emu_arm64_vm_read(vm, address, &bits, arg.size, false)) {
				*fault_address = address;
				return -EFAULT;
			}
			stack += arg.size;
		}
		emu_host_call_add(&call, floating, value_bits(bits, arg.size, lib->types[index].kind == EMU_HL_SINT));
	}
	const struct emu_aapcs64_ret result = emu_host_call_run(&call, symbol.target);
	const unsigned kind = lib->types[fn->ref].kind;
	const unsigned size = layouts[fn->ref].size;
	if (kind == EMU_HL_POINTER) {
		state->x[0] = intern_string(vm, (const char*)(uintptr_t)result.x0);
	} else if (kind == EMU_HL_FLOAT) {
		state->v[0][0] = value_bits(result.d0_bits, size, false);
		state->v[0][1] = 0;
	} else if (kind != EMU_HL_VOID) {
		state->x[0] = value_bits(result.x0, size, false);
		if (kind == EMU_HL_SINT && size < 4)
			state->x[0] = (uint32_t)value_bits(result.x0, size, true);
	}
	return 0;
}

int emu_arm64_hostlib_dispatch(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state, uintptr_t instruction,
	uintptr_t* fault_address, emu_arm64_hostlib_callback callback)
{
	const uint64_t slot = state->x[8] - DARLING_EMU_DLSYM_SYSCALL_BASE;
	if (slot >= DARLING_EMU_DLSYM_MAX_SLOTS)
		return -ENOSYS;
	pthread_mutex_lock(&lock);
	struct hostlib_symbol symbol = {0};
	if (slot < symbol_count && instruction == (uintptr_t)&stubs[slot][2])
		symbol = symbols[slot];
	pthread_mutex_unlock(&lock);
	if (!symbol.target)
		return -ENOSYS;
	switch (symbol.memory_op) {
	case HOSTLIB_MEM_ALLOC:
	case HOSTLIB_MEM_ALLOC_ARRAY:
		if (!allocate_buffer(vm, symbol, state))
			state->x[0] = 0;
		return 0;
	case HOSTLIB_MEM_FREE:
	case HOSTLIB_MEM_FREEP:
		return release_buffer(vm, symbol, state->x[0], fault_address);
	case HOSTLIB_AVIO_ALLOC:
		state->x[0] = avio_allocate(vm, symbol, state);
		return 0;
	case HOSTLIB_AVIO_FREE:
		*fault_address = state->x[0];
		return avio_release(vm, symbol, state->x[0]);
	case HOSTLIB_AVIO_READ:
	case HOSTLIB_AVIO_SEEK:
	case HOSTLIB_AVIO_SIZE:
		*fault_address = state->x[0];
		return avio_operation(vm, symbol, state, fault_address, callback);
	case HOSTLIB_FORMAT_ALLOC:
		state->x[0] = format_allocate(vm, symbol);
		return 0;
	case HOSTLIB_FORMAT_FREE:
	case HOSTLIB_FORMAT_CLOSE:
		*fault_address = state->x[0];
		return format_release(vm, symbol, state->x[0]);
	case HOSTLIB_FORMAT_OPEN:
	case HOSTLIB_FORMAT_PROBE:
		*fault_address = state->x[0];
		return format_operation(vm, symbol, state, fault_address, callback);
	case HOSTLIB_PACKET_SIDE_DATA_GET:
		return packet_side_data_get(vm, symbol, state, fault_address);
	case HOSTLIB_CODEC_FIND:
		state->x[0] = codec_find(vm, symbol, (int32_t)state->x[0]);
		return 0;
	case HOSTLIB_CODEC_ALLOC:
		state->x[0] = codec_allocate(vm, symbol, state->x[0]);
		return 0;
	case HOSTLIB_CODEC_FREE:
		*fault_address = state->x[0];
		return codec_release(vm, symbol, state->x[0]);
	case HOSTLIB_CODEC_PARAMETERS:
		state->x[0] = (uint32_t)codec_parameters(vm, symbol, state->x[0], state->x[1]);
		return 0;
	case HOSTLIB_CODEC_OPEN:
		state->x[0] = (uint32_t)codec_open(vm, symbol, state->x[0], state->x[1], state->x[2]);
		return 0;
	case HOSTLIB_OPT_ARRAY_SIZE:
	case HOSTLIB_OPT_ARRAY:
		state->x[0] = (uint32_t)codec_read_option(vm, symbol, state->x);
		return 0;
	case HOSTLIB_MEM_NONE:
		return invoke(vm, state, symbol, fault_address);
	}
	return -ENOSYS;
}
