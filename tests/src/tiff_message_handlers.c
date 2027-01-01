/*
 * Copyright (C) 2027 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The handlers a program sets for the errors and warnings of the host's libtiff: they get the arguments of the message,
 * and the setters return the handler that was set before, also libtiff's own, which can be called and set again.
 * TIFFGetField stores one or more values where its variadic arguments say. It is called through a type with fixed
 * arguments: the host takes them in registers, and a variadic call of ARM64 code would put them on the stack.
 */

#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

typedef void (*handler)(const char* module, const char* format, va_list args);
typedef void (*handler_ext)(void* client, const char* module, const char* format, va_list args);
typedef void* (*open_function)(const char*, const char*, void*, ssize_t (*)(void*, void*, ssize_t),
	ssize_t (*)(void*, void*, ssize_t), unsigned long long (*)(void*, unsigned long long, int), int (*)(void*),
	unsigned long long (*)(void*), int (*)(void*, void**, unsigned long long*),
	void (*)(void*, void*, unsigned long long));

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL %d: %s\n", __LINE__, #condition); ++failures; } } while (0)

struct memory { const unsigned char* bytes; size_t size, position; };

// "II", the magic number 42, one directory at 8 with the width, the height and the place of a strip, but not
// its size: libtiff warns that it has to work it out
static const unsigned char no_strip_size[] = {
	'I', 'I', 42, 0, 8, 0, 0, 0, 3, 0,
	0x00, 0x01, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,
	0x01, 0x01, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,
	0x11, 0x01, 3, 0, 1, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0,
};
static const unsigned char no_tiff[] = { 'x', 'y', 'z', 'z', 0, 0, 0, 0 };

static ssize_t read_bytes(void* client, void* buffer, ssize_t size)
{
	struct memory* memory = client;
	size_t left = memory->position < memory->size ? memory->size - memory->position : 0;
	if ((size_t)size > left)
		size = (ssize_t)left;
	memcpy(buffer, memory->bytes + memory->position, (size_t)size);
	memory->position += (size_t)size;
	return size;
}

static ssize_t write_bytes(void* client, void* buffer, ssize_t size) { (void)client; (void)buffer; (void)size; return -1; }
static unsigned long long seek_bytes(void* client, unsigned long long offset, int whence)
{
	struct memory* memory = client;
	if (whence == SEEK_CUR)
		offset += memory->position;
	else if (whence == SEEK_END)
		offset += memory->size;
	return memory->position = (size_t)offset;
}
static int close_bytes(void* client) { (void)client; return 0; }
static unsigned long long size_bytes(void* client) { return ((struct memory*)client)->size; }
static int map_bytes(void* client, void** base, unsigned long long* size) { (void)client; (void)base; (void)size; return 0; }
static void unmap_bytes(void* client, void* base, unsigned long long size) { (void)client; (void)base; (void)size; }

static char errors[1024], warnings[1024], ext_warnings[1024];
static void* ext_client;
static handler own_warning_handler;

static void on_error(const char* module, const char* format, va_list args)
{
	(void)module;
	vsnprintf(errors, sizeof(errors), format, args);
}

static void on_warning(const char* module, const char* format, va_list args)
{
	(void)module;
	va_list copy;
	va_copy(copy, args);
	vsnprintf(warnings, sizeof(warnings), format, copy);
	va_end(copy);
	if (own_warning_handler)
		own_warning_handler("chained", format, args);
}

static void on_warning_ext(void* client, const char* module, const char* format, va_list args)
{
	(void)module;
	ext_client = client;
	vsnprintf(ext_warnings, sizeof(ext_warnings), format, args);
}

int main(void)
{
	void* library = dlopen("/usr/lib/native/libtiff.dylib", RTLD_NOW);
	if (!library) {
		printf("FAIL: %s\n", dlerror());
		return 1;
	}
	handler (*set_error)(handler) = (handler (*)(handler))dlsym(library, "TIFFSetErrorHandler");
	handler (*set_warning)(handler) = (handler (*)(handler))dlsym(library, "TIFFSetWarningHandler");
	handler_ext (*set_warning_ext)(handler_ext) = (handler_ext (*)(handler_ext))dlsym(library, "TIFFSetWarningHandlerExt");
	open_function open_tiff = (open_function)dlsym(library, "TIFFClientOpen");
	int (*get_field)(void*, unsigned, void*, void*) = (int (*)(void*, unsigned, void*, void*))dlsym(library, "TIFFGetField");
	void (*close_tiff)(void*) = (void (*)(void*))dlsym(library, "TIFFClose");
	if (!set_error || !set_warning || !set_warning_ext || !open_tiff || !close_tiff || !get_field) {
		printf("FAIL: a function is missing\n");
		return 1;
	}
#define OPEN(memory) open_tiff("test", "r", memory, read_bytes, write_bytes, seek_bytes, close_bytes, size_bytes, map_bytes, unmap_bytes)

	const handler own_error = set_error(on_error);
	own_warning_handler = set_warning(on_warning);
	CHECK(own_error != NULL && own_error != on_error);
	CHECK(own_warning_handler != NULL && own_warning_handler != on_warning);
	CHECK(set_warning_ext(on_warning_ext) == NULL);

	struct memory bad = { no_tiff, sizeof(no_tiff), 0 };
	CHECK(OPEN(&bad) == NULL);
	CHECK(strstr(errors, "31096") != NULL); // the bytes "xy" as a number, an argument of the message
	CHECK(warnings[0] == '\0');

	struct memory good = { no_strip_size, sizeof(no_strip_size), 0 };
	void* tiff = OPEN(&good);
	CHECK(tiff != NULL);
	if (tiff) {
		unsigned width = 0;
		const unsigned long long* sizes = NULL;
		unsigned short extra_count = 99;
		const unsigned short* extra_types = NULL;
		CHECK(get_field(tiff, 256, &width, NULL) == 1 && width == 1);
		CHECK(get_field(tiff, 279, &sizes, NULL) == 1 && sizes && sizes[0] == 1); // StripByteCounts, an array of libtiff
		CHECK(get_field(tiff, 270, &sizes, NULL) == 0); // ImageDescription, which the file does not have
		int (*get_default)(void*, unsigned, void*, void*) =
			(int (*)(void*, unsigned, void*, void*))dlsym(library, "TIFFGetFieldDefaulted");
		CHECK(get_default && get_default(tiff, 338, &extra_count, &extra_types) == 1 && extra_count == 0); // two values
		int (*read_image)(void*, unsigned, unsigned, unsigned*, int, int) =
			(int (*)(void*, unsigned, unsigned, unsigned*, int, int))dlsym(library, "TIFFReadRGBAImageOriented");
		unsigned pixel = 0;
		CHECK(read_image && read_image(tiff, 1, 1, &pixel, 1, 1) == 1 && (pixel == 0xff000000 || pixel == 0xffffffff));
		close_tiff(tiff);
	}
	CHECK(strstr(warnings, "StripByteCounts") != NULL);
	CHECK(strcmp(warnings, ext_warnings) == 0);
	CHECK(ext_client == &good);

	CHECK(set_warning_ext(NULL) == on_warning_ext);
	CHECK(set_warning(NULL) == on_warning);
	warnings[0] = ext_warnings[0] = '\0';
	good.position = 0;
	tiff = OPEN(&good);
	CHECK(tiff != NULL);
	if (tiff)
		close_tiff(tiff);
	CHECK(warnings[0] == '\0' && ext_warnings[0] == '\0');

	// libtiff's own handlers, back in place
	CHECK(set_warning(own_warning_handler) == NULL);
	CHECK(set_warning(on_warning) == own_warning_handler);
	CHECK(set_error(own_error) == on_error);
	CHECK(set_error(own_error) == own_error);

	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
