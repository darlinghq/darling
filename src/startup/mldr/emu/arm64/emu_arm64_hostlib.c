/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_hostlib.h"
#include "emu_arm64_hostcall.h"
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
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define MAX_LIBRARIES 32

struct hostlib_handle {
	void* dso;
	const struct emu_hl_library* description;   // NULL for a library without one: see lookup_symbol
};

struct special_op;

struct hostlib_symbol {
	const void* target;
	const struct emu_hl_library* library;
	const struct emu_hl_func* function;
	const struct special_op* special;   // NULL: the bridge's generic call
};

// A described function's guest entry: x8 is the indirect result register of AAPCS64, which a function returning a
// large aggregate gets its buffer in, so the stub keeps it in x17 (IP1, free at a call) and puts the call number in
// x8 for the supervisor call.
typedef uint32_t hostlib_stub[8];

static void write_stub(uint32_t code[8], uint32_t number)
{
	code[0] = 0xaa0803f1;                           // mov x17, x8
	code[1] = 0xd2800008 | ((number & 0xffff) << 5); // movz x8, lo16
	code[2] = 0xf2a00008 | ((number >> 16) << 5);    // movk x8, hi16, lsl #16
	code[3] = 0xd4000001;                           // svc #0
	code[4] = 0xd65f03c0;                           // ret
	code[5] = code[6] = code[7] = 0xd4200000;       // brk #0
}

struct hostlib_string {
	struct hostlib_string* next;
	uintptr_t guest;
	uint64_t owner;
	size_t size;
	char contents[];
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct hostlib_handle libraries[MAX_LIBRARIES];
static size_t library_count;
static struct hostlib_symbol symbols[DARLING_EMU_DLSYM_MAX_SLOTS];
static size_t symbol_count;
static hostlib_stub* stubs;
static struct hostlib_string* strings;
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
	if (!description)
		snprintf(soname, sizeof(soname), "%s", name);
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
	// The handle is the host's own, so that it means the same to host functions the guest passes it to.
	const uintptr_t token = i < library_count ? (uintptr_t)dso : 0;
	pthread_mutex_unlock(&lock);
	if (!added)
		dlclose(dso);
	if (!token)
		set_error("%s: too many libraries open", name);
	else
		emu_arm64_vm_show_host(vm);
	return token;
}

int emu_arm64_hostlib_close(uintptr_t token)
{
	pthread_mutex_lock(&lock);
	size_t i = 0;
	for (; i < library_count && (uintptr_t)libraries[i].dso != token; ++i)
		;
	const bool known = token && i < library_count;
	pthread_mutex_unlock(&lock);
	if (!known) {
		set_error("invalid library handle");
		return -1;
	}
	return 0;
}

uintptr_t emu_arm64_hostlib_intern_string(struct emu_arm64_vm* vm, const char* text)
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

// FFmpeg's objects are the host's own: the guest gets the host addresses of the contexts, frames, packets and
// buffers libavcodec, libavformat and libavutil allocate, and reads and writes their fields in place (host memory is
// visible to the guest), as a native caller does. That needs the guest's layout of every struct it reaches so to be
// the host's, which ffmpeg_layouts_match checks. A buffer from av_malloc() that the guest hands over to FFmpeg (the
// extradata of a codec context, the buffer of an I/O context) is then FFmpeg's to free or reallocate, as its
// documentation has it. For the callbacks the guest sets in them, see lend_functions in emu_arm64_hostcall.c.
//
// What the descriptions cannot pass are the va_list and FILE parameters, which are not the same type on both sides
// (darwin-arm64-skip in ffmpeg.hostlib), and log callbacks, which take a va_list. Those functions have operations of
// their own here. The printf-like functions are described here with the format argument their variadic arguments
// follow, for every FFmpeg version the generated descriptions are of.
enum special_op_kind {
	FFMPEG_PRINTF = 1,      // variadic arguments as a printf format says
	FFMPEG_VA_LIST,         // a printf format and the va_list of its arguments
	FFMPEG_LOG_CALLBACK,    // av_log_set_callback()
	FFMPEG_FILE,            // writes to the FILE that is its first argument
	FFMPEG_FOPEN,           // av_fopen_utf8(), which returns a FILE
	TIFF_SET_HANDLER,       // sets the handler for libtiff's errors or warnings
	TIFF_GET_FIELD,         // variadic arguments that are all pointers, as many as the tag has
	TIFF_CALL_HANDLER,      // a handler of the host's own, which TIFF_SET_HANDLER gave to the guest
};

struct special_op {
	const char* name;
	enum special_op_kind op;
	uint8_t format;   // FFMPEG_VA_LIST, TIFF_*_HANDLER (of the handler): the argument indexes of the format and the va_list
	uint8_t va;
	struct emu_hl_ann variadic;   // FFMPEG_PRINTF
};

#define FFMPEG_PRINTF_AT(format) { .arg = EMU_HL_VA_ARG, .kind = EMU_HL_A_VARARGS, .value = EMU_HL_VA_PRINTF | ((format) << 8) }

static const struct special_op ffmpeg_ops[] = {
	{ "av_log", FFMPEG_PRINTF, 0, 0, FFMPEG_PRINTF_AT(3) },
	{ "av_log_once", FFMPEG_PRINTF, 0, 0, FFMPEG_PRINTF_AT(5) },
	{ "avio_printf", FFMPEG_PRINTF, 0, 0, FFMPEG_PRINTF_AT(2) },
	{ "av_vlog", FFMPEG_VA_LIST, 2, 3 },
	{ "av_log_default_callback", FFMPEG_VA_LIST, 2, 3 },
	{ "av_log_format_line", FFMPEG_VA_LIST, 2, 3 },
	{ "av_log_format_line2", FFMPEG_VA_LIST, 2, 3 },
	{ "avio_vprintf", FFMPEG_VA_LIST, 1, 2 },
	{ "av_log_set_callback", FFMPEG_LOG_CALLBACK, 0, 0 },
	{ "av_hex_dump", FFMPEG_FILE, 0, 0 },
	{ "av_pkt_dump2", FFMPEG_FILE, 0, 0 },
	{ "av_fopen_utf8", FFMPEG_FOPEN, 0, 0 },
};

// libtiff's handlers for errors and warnings take a va_list too. The Ext handlers get the client data of the file as
// their first argument. tiff_handlers has an entry for each of these setters, in this order.
static const struct special_op tiff_setters[] = {
	{ "TIFFSetErrorHandler", TIFF_SET_HANDLER, 1, 2 },
	{ "TIFFSetWarningHandler", TIFF_SET_HANDLER, 1, 2 },
	{ "TIFFSetErrorHandlerExt", TIFF_SET_HANDLER, 2, 3 },
	{ "TIFFSetWarningHandlerExt", TIFF_SET_HANDLER, 2, 3 },
};
static const struct special_op tiff_getters[] = {
	{ "TIFFGetField", TIFF_GET_FIELD },
	{ "TIFFGetFieldDefaulted", TIFF_GET_FIELD },
};
#define TIFF_SETTER_COUNT (sizeof(tiff_setters) / sizeof(*tiff_setters))

static const struct special_op* special_op_for(const struct emu_hl_library* lib, const struct emu_hl_func* fn)
{
	if (!strcmp(lib->name, "tiff")) {
		for (size_t i = 0; i < TIFF_SETTER_COUNT; ++i) {
			if (!strcmp(emu_hl_name(lib, fn->name), tiff_setters[i].name))
				return &tiff_setters[i];
		}
		for (size_t i = 0; i < sizeof(tiff_getters) / sizeof(*tiff_getters); ++i) {
			if (!strcmp(emu_hl_name(lib, fn->name), tiff_getters[i].name))
				return &tiff_getters[i];
		}
		return NULL;
	}
	if (strcmp(lib->name, "ffmpeg") != 0)
		return NULL;
	for (size_t i = 0; i < sizeof(ffmpeg_ops) / sizeof(*ffmpeg_ops); ++i) {
		if (!strcmp(emu_hl_name(lib, fn->name), ffmpeg_ops[i].name))
			return &ffmpeg_ops[i];
	}
	return NULL;
}

static bool layout_matches(const struct emu_hl_library* lib, const char* name, size_t size)
{
	int id = emu_hl_type_named(lib, name);
	if (id < 0) {
		// a struct the declarations only use as const has only that type
		char qualified[64];
		snprintf(qualified, sizeof(qualified), "const %s", name);
		id = emu_hl_type_named(lib, qualified);
	}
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

// The structs the guest reads and writes in host memory have the same layout for the guest (its Darwin ARM64
// description) as for the host library (its x86-64 description, and the headers mldr was built with, which are the
// ones Darling's frameworks are built with). The versions of the libraries are those of the headers.
static bool ffmpeg_layouts_match(const struct emu_hl_library* lib, void* dso)
{
	static const struct { const char* function; unsigned major; } versions[] = {
		{ "avutil_version", LIBAVUTIL_VERSION_MAJOR },
		{ "avcodec_version", LIBAVCODEC_VERSION_MAJOR },
		{ "avformat_version", LIBAVFORMAT_VERSION_MAJOR },
	};
	for (size_t i = 0; i < sizeof(versions) / sizeof(*versions); ++i) {
		unsigned (*version)(void) = dlsym(dso, versions[i].function);
		// one library of the group: the others have their own handles
		if (version && version() >> 16 != versions[i].major)
			return false;
	}
	return layout_matches(lib, "struct AVCodecContext", sizeof(AVCodecContext)) &&
		layout_matches(lib, "struct AVCodec", sizeof(AVCodec)) &&
		layout_matches(lib, "struct AVCodecParameters", sizeof(AVCodecParameters)) &&
		layout_matches(lib, "struct AVFrame", sizeof(AVFrame)) &&
		layout_matches(lib, "struct AVPacket", sizeof(AVPacket)) &&
		layout_matches(lib, "struct AVPacketSideData", sizeof(AVPacketSideData)) &&
		layout_matches(lib, "struct AVChannelLayout", sizeof(AVChannelLayout)) &&
		layout_matches(lib, "struct AVChannelCustom", sizeof(AVChannelCustom)) &&
		layout_matches(lib, "struct AVIOContext", sizeof(AVIOContext)) &&
		layout_matches(lib, "struct AVFormatContext", sizeof(AVFormatContext)) &&
		layout_matches(lib, "struct AVStream", sizeof(AVStream));
}

// A function that takes a printf format and a va_list: the guest's va_list becomes the host's.
static int ffmpeg_va_list_call(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	const struct hostlib_symbol* symbol, uintptr_t* fault_address)
{
	const struct special_op* op = symbol->special;
	struct emu_arm64_sysv_va_list args;
	if (!emu_arm64_hostcall_va_list(vm, state->x[op->format], state->x[op->va], &args)) {
		// A format the host cannot be given the arguments for: nothing is logged, and a line to format stays empty.
		const char empty = '\0';
		if (!strncmp(op->name, "av_log_format_line", 18) && (int32_t)state->x[5] > 0 &&
			!emu_arm64_vm_write(vm, state->x[4], &empty, 1)) {
			*fault_address = state->x[4];
			return -EFAULT;
		}
		state->x[0] = (uint32_t)AVERROR(EINVAL);
		return 0;
	}
	struct emu_host_call call = {0};
	const unsigned count = symbol->library->types[symbol->function->type].count;
	for (unsigned i = 0; i < count; ++i)
		emu_host_call_add(&call, false, i == op->va ? (uintptr_t)&args : state->x[i]);
	state->x[0] = emu_host_call_run(&call, symbol->target).x0;
	return 0;
}

// av_log_set_callback(): the guest's callback gets every message logged on a thread that runs guest code. A message
// libavcodec logs from a thread of its own (frame or slice threads) goes to av_log_default_callback() instead: guest
// code runs only on guest threads. lookup_symbol finds av_log_default_callback with av_log_set_callback.
static void (*log_default)(void*, int, const char*, va_list);
static void* _Atomic log_guest;

#define GUEST_VA_SLOTS 32

// A message with a va_list for a callback of the guest: its arguments as a Darwin va_list in slots. Returns the format
// to go with it. For a format whose arguments the guest cannot be given as they are, that is "%s", and the message is
// formatted here.
static const char* message_for_guest(const char* format, va_list args, uint64_t slots[GUEST_VA_SLOTS],
	char* message, size_t capacity)
{
	va_list copy;
	va_copy(copy, args);
	const bool converted = emu_arm64_hostcall_darwin_va_list(format, copy, slots, GUEST_VA_SLOTS);
	va_end(copy);
	if (converted)
		return format;
	vsnprintf(message, capacity, format, args);
	slots[0] = (uintptr_t)message;
	return "%s";
}

static void log_to_guest(void* context, int level, const char* format, va_list args)
{
	void (*callback)(void*, int, const char*, const uint64_t*) = atomic_load(&log_guest);
	if (!callback || !emu_arm64_hostcall_active()) {
		if (log_default)
			log_default(context, level, format, args);
		return;
	}
	uint64_t slots[GUEST_VA_SLOTS];
	char message[1024];
	callback(context, level, message_for_guest(format, args, slots, message, sizeof(message)), slots);
}

static void ffmpeg_set_log_callback(struct emu_arm64_vm* vm, const struct darling_emu_arm64_state* state,
	const struct hostlib_symbol* symbol)
{
	const uintptr_t guest = state->x[0];
	void (*set)(void (*)(void*, int, const char*, va_list)) = (void*)symbol->target;
	if (!guest) {
		atomic_store(&log_guest, NULL);
		set(NULL);
		return;
	}
	// av_log_default_callback as the guest has it (a stub of ours) stands for the host's own
	pthread_mutex_lock(&lock);
	const void* host = NULL;
	for (size_t i = 0; i < symbol_count; ++i) {
		if ((uintptr_t)stubs[i] == guest && symbols[i].function &&
			!strcmp(emu_hl_name(symbols[i].library, symbols[i].function->name), "av_log_default_callback"))
			host = symbols[i].target;
	}
	pthread_mutex_unlock(&lock);
	if (host) {
		atomic_store(&log_guest, NULL);
		set((void (*)(void*, int, const char*, va_list))host);
		return;
	}
	void* stub = emu_arm64_vm_access(vm, guest, 4, PROT_EXEC) ? emu_arm64_callback_for(NULL, -1, guest) : NULL;
	if (!stub)
		return;
	atomic_store(&log_guest, stub);
	set(log_to_guest);
}

// The guest's FILE is its C library's, which the host's stdio cannot use; what the function writes goes to the
// file descriptor the FILE writes to. Darwin's struct __sFILE (<_stdio.h>) has the descriptor as the short _file
// after the buffer pointer, two ints and the short flags. The guest's buffered output is not flushed first.
#define DARWIN_FILE_DESCRIPTOR_OFFSET 18

static int ffmpeg_file_call(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	const struct hostlib_symbol* symbol, uintptr_t* fault_address)
{
	int16_t descriptor;
	if (!emu_arm64_vm_read(vm, state->x[0] + DARWIN_FILE_DESCRIPTOR_OFFSET, &descriptor, sizeof(descriptor), false)) {
		*fault_address = state->x[0];
		return -EFAULT;
	}
	const int copy = descriptor >= 0 ? dup(descriptor) : -1;
	FILE* file = copy >= 0 ? fdopen(copy, "w") : NULL;
	if (!file) {
		if (copy >= 0)
			close(copy);
		return 0;
	}
	struct emu_host_call call = {0};
	const unsigned count = symbol->library->types[symbol->function->type].count;
	for (unsigned i = 0; i < count; ++i)
		emu_host_call_add(&call, false, i == 0 ? (uintptr_t)file : state->x[i]);
	emu_host_call_run(&call, symbol->target);
	fclose(file);
	return 0;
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
		write_stub(code[i], DARLING_EMU_DLSYM_SYSCALL_BASE + i);
	if (emu_arm64_vm_protect(vm, start, size, PROT_READ | PROT_EXEC) < 0) {
		emu_arm64_vm_unmap(vm, start, size);
		return false;
	}
	stubs = code;
	return true;
}

// The guest entry of a host function; 0 when there are no more. The caller holds the lock.
static uintptr_t stub_for(struct emu_arm64_vm* vm, struct hostlib_symbol symbol)
{
	size_t i = 0;
	for (; i < symbol_count; ++i) {
		if (symbols[i].target == symbol.target && symbols[i].function == symbol.function)
			break;
	}
	if (i == symbol_count && i < DARLING_EMU_DLSYM_MAX_SLOTS && (stubs || allocate_stubs(vm)))
		symbols[symbol_count++] = symbol;
	return i < symbol_count ? (uintptr_t)stubs[i] : 0;
}

// The handlers the guest set, for each of tiff_setters: its own function, and the host function that runs it.
static struct tiff_handler {
	uintptr_t guest;
	void* _Atomic run;
} tiff_handlers[TIFF_SETTER_COUNT];

// libtiff calls the handlers on the thread that called it, so there is a guest thread to run the guest's.
static void tiff_message(size_t setter, const char* module, const char* format, va_list args)
{
	void (*handler)(const char*, const char*, const uint64_t*) = atomic_load(&tiff_handlers[setter].run);
	if (!handler || !emu_arm64_hostcall_active())
		return;
	uint64_t slots[GUEST_VA_SLOTS];
	char message[1024];
	handler(module, message_for_guest(format, args, slots, message, sizeof(message)), slots);
}

static void tiff_message_ext(size_t setter, void* client, const char* module, const char* format, va_list args)
{
	void (*handler)(void*, const char*, const char*, const uint64_t*) = atomic_load(&tiff_handlers[setter].run);
	if (!handler || !emu_arm64_hostcall_active())
		return;
	uint64_t slots[GUEST_VA_SLOTS];
	char message[1024];
	handler(client, module, message_for_guest(format, args, slots, message, sizeof(message)), slots);
}

static void tiff_error(const char* module, const char* format, va_list args)
{
	tiff_message(0, module, format, args);
}

static void tiff_warning(const char* module, const char* format, va_list args)
{
	tiff_message(1, module, format, args);
}

static void tiff_error_ext(void* client, const char* module, const char* format, va_list args)
{
	tiff_message_ext(2, client, module, format, args);
}

static void tiff_warning_ext(void* client, const char* module, const char* format, va_list args)
{
	tiff_message_ext(3, client, module, format, args);
}

// TIFFSetErrorHandler() and its siblings return the handler that was set before. The first one is libtiff's own; the
// guest gets a stub for it, which it can call and set again.
static void tiff_set_handler(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	const struct hostlib_symbol* symbol)
{
	static const void* const bridges[TIFF_SETTER_COUNT] = { tiff_error, tiff_warning, tiff_error_ext, tiff_warning_ext };
	static const struct special_op call_ops[TIFF_SETTER_COUNT] = {
		{ "", TIFF_CALL_HANDLER, 1, 2 }, { "", TIFF_CALL_HANDLER, 1, 2 },
		{ "", TIFF_CALL_HANDLER, 2, 3 }, { "", TIFF_CALL_HANDLER, 2, 3 },
	};
	const size_t setter = symbol->special - tiff_setters;
	const void* (*set)(const void*) = (void*)symbol->target;
	const uintptr_t guest = state->x[0];
	void* run = NULL;
	if (guest && emu_arm64_vm_access(vm, guest, 4, PROT_EXEC))
		run = emu_arm64_callback_for(NULL, -1, guest);

	pthread_mutex_lock(&lock);
	const void* host = run ? bridges[setter] : NULL;
	for (size_t i = 0; guest && i < symbol_count; ++i) {
		if ((uintptr_t)stubs[i] == guest && symbols[i].special && symbols[i].special->op == TIFF_CALL_HANDLER)
			host = symbols[i].target;
	}
	struct tiff_handler* handler = &tiff_handlers[setter];
	const uintptr_t previous_guest = handler->guest;
	handler->guest = guest;
	atomic_store(&handler->run, run);
	const void* previous = set(host);
	if (previous == bridges[setter])
		state->x[0] = previous_guest;
	else if (previous)
		state->x[0] = stub_for(vm, (struct hostlib_symbol){ previous, symbol->library, symbol->function, &call_ops[setter] });
	else
		state->x[0] = 0;
	pthread_mutex_unlock(&lock);
}

// TIFFGetField(tiff, tag, ...): the arguments after the tag say where the values go, at most three of them (a colour map).
// Darling's ARM64 code passes them in the registers after the named ones, as AAPCS64 on Linux takes them. For a tag with
// fewer, libtiff does not read the others. A value that is a pointer points to libtiff's own memory, which the guest can
// read.
static void tiff_get_field(struct darling_emu_arm64_state* state, const struct hostlib_symbol* symbol)
{
	struct emu_host_call call = {0};
	emu_host_call_add(&call, false, state->x[0]);
	emu_host_call_add(&call, false, (uint32_t)state->x[1]);
	for (unsigned i = 2; i < 5; ++i)
		emu_host_call_add(&call, false, state->x[i]);
	state->x[0] = (uint32_t)emu_host_call_run(&call, symbol->target).x0;
}

static void tiff_call_handler(struct emu_arm64_vm* vm, const struct darling_emu_arm64_state* state,
	const struct hostlib_symbol* symbol)
{
	const struct special_op* op = symbol->special;
	struct emu_arm64_sysv_va_list args;
	if (!emu_arm64_hostcall_va_list(vm, state->x[op->format], state->x[op->va], &args))
		return; // a format the host cannot be given the arguments for: no message
	struct emu_host_call call = {0};
	for (unsigned i = 0; i <= op->va; ++i)
		emu_host_call_add(&call, false, i == op->va ? (uintptr_t)&args : state->x[i]);
	emu_host_call_run(&call, symbol->target);
}

static uintptr_t lookup_symbol(struct emu_arm64_vm* vm, uintptr_t token, uintptr_t address)
{
	char name[256];
	if (emu_arm64_vm_read_string(vm, address, name, sizeof(name)) != 0)
		return 0;
	pthread_mutex_lock(&lock);
	struct hostlib_handle handle = {0};
	for (size_t i = 0; token && i < library_count; ++i) {
		if (libraries[i].dso == (void*)token)
			handle = libraries[i];
	}
	pthread_mutex_unlock(&lock);
	if (!token) {
		// dlsym(RTLD_DEFAULT): the host's own symbols. mldr replaces the C library's allocation functions for 32-bit
		// programs (emu_lowheap32.c); ARM64 code may not call into mldr and gets the C library's.
		emu_arm64_vm_show_host(vm);
		void* const found = dlsym(RTLD_NEXT, name);
		return (uintptr_t)(found ? found : dlsym(RTLD_DEFAULT, name));
	}
	if (!handle.dso)
		return 0;

	const void* target = dlsym(handle.dso, name);
	if (!target)
		return 0;
	// The description of the library version that has the symbol (FFmpeg and libjpeg have several).
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* function = handle.description ? emu_hl_find_provider(name, target, &lib) : NULL;
	if (!function || lib != handle.description) {
		// Data (the guest reads host memory directly) and the functions of a library without a description, or
		// that its description does not have: the host address. A guest call branches there and is made by
		// emu_arm64_hostcall_enter_host, with the argument registers in order.
		return (uintptr_t)target;
	}
	const struct special_op* special = special_op_for(lib, function);
	const char* reason = NULL;
	if (special && special->op == FFMPEG_PRINTF) {
		if (!emu_arm64_hostcall_supported(lib, function->type, &special->variadic, 1, &reason))
			return 0;
	} else if (!special && (lib->darwin_arm64->unsupported_functions[function - lib->funcs] ||
		!emu_arm64_hostcall_supported(lib, function->type, lib->anns + function->ann_first, function->ann_count,
			&reason))) {
		return 0;
	}
	if (!strcmp(lib->name, "ffmpeg") && !ffmpeg_layouts_match(lib, handle.dso))
		return 0;
	if (special && special->op == FFMPEG_LOG_CALLBACK && !log_default) {
		log_default = dlsym(handle.dso, "av_log_default_callback");
		if (!log_default)
			return 0;
	}

	pthread_mutex_lock(&lock);
	const uintptr_t stub = stub_for(vm, (struct hostlib_symbol){ target, lib, function, special });
	pthread_mutex_unlock(&lock);
	// Out of stubs, a function that needs no operation of the bridge's own is entered at its host address, where
	// emu_arm64_hostcall_enter_host finds its description by its symbol.
	return stub ? stub : !special ? (uintptr_t)target : 0;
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
	const uintptr_t message = emu_arm64_hostlib_intern_string(vm, last_error);
	last_error[0] = '\0';
	return message;
}

static int dispatch_symbol(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state, struct hostlib_symbol symbol,
	uintptr_t* fault_address, emu_arm64_hostlib_callback callback);

int emu_arm64_hostlib_dispatch(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state, uintptr_t instruction,
	uintptr_t* fault_address, emu_arm64_hostlib_callback callback)
{
	const uint64_t slot = state->x[8] - DARLING_EMU_DLSYM_SYSCALL_BASE;
	if (slot >= DARLING_EMU_DLSYM_MAX_SLOTS)
		return -ENOSYS;
	pthread_mutex_lock(&lock);
	struct hostlib_symbol symbol = {0};
	if (slot < symbol_count && instruction == (uintptr_t)&stubs[slot][3])
		symbol = symbols[slot];
	pthread_mutex_unlock(&lock);
	if (!symbol.target)
		return -ENOSYS;
	state->x[8] = state->x[17];
	struct emu_arm64_active_call active = { vm, state, callback, NULL };
	emu_arm64_hostcall_push(&active);
	const int result = dispatch_symbol(vm, state, symbol, fault_address, callback);
	emu_arm64_hostcall_pop(&active);
	return result;
}

static int dispatch_symbol(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state, struct hostlib_symbol symbol,
	uintptr_t* fault_address, emu_arm64_hostlib_callback callback)
{
	(void)callback;
	if (!symbol.special) {
		return emu_arm64_hostcall_invoke(vm, state, symbol.library, symbol.function, symbol.function->type,
			symbol.library->anns + symbol.function->ann_first, symbol.function->ann_count, symbol.target,
			fault_address);
	}
	switch (symbol.special->op) {
	case FFMPEG_PRINTF:
		return emu_arm64_hostcall_invoke(vm, state, symbol.library, symbol.function, symbol.function->type,
			&symbol.special->variadic, 1, symbol.target, fault_address);
	case FFMPEG_VA_LIST:
		return ffmpeg_va_list_call(vm, state, &symbol, fault_address);
	case FFMPEG_LOG_CALLBACK:
		ffmpeg_set_log_callback(vm, state, &symbol);
		return 0;
	case FFMPEG_FILE:
		return ffmpeg_file_call(vm, state, &symbol, fault_address);
	case FFMPEG_FOPEN:
		// The FILE would be the host's, which the guest's stdio cannot use: the call fails, as fopen() can.
		state->x[0] = 0;
		return 0;
	case TIFF_SET_HANDLER:
		tiff_set_handler(vm, state, &symbol);
		return 0;
	case TIFF_GET_FIELD:
		tiff_get_field(state, &symbol);
		return 0;
	case TIFF_CALL_HANDLER:
		tiff_call_handler(vm, state, &symbol);
		return 0;
	}
	return -ENOSYS;
}
