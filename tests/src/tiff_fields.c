/*
 * Copyright (C) 2027 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * TIFFSetField, TIFFGetField and TIFFPrintDirectory of the host's libtiff: what follows the tag (integers, floating-point
 * values, two values, arrays with and without a count) and, for ARM64 programs in the emulator, a directory printed
 * to a FILE of the program. On x86_64 the host's libtiff gets the program's own FILE, which its stdio cannot use.
 */

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

// ARM64 programs in the emulator pass the values through a type with fixed arguments, which puts them in registers:
// a variadic call of ARM64 code would put them on the stack.
#ifdef __arm64__
#define TAIL(...) __VA_ARGS__
#else
#define TAIL(...) ...
#endif

typedef int (*call_int)(void*, unsigned, TAIL(int));
typedef int (*call_double)(void*, unsigned, TAIL(double));
typedef int (*call_two_ints)(void*, unsigned, TAIL(int, int));
typedef int (*call_pointer)(void*, unsigned, TAIL(const void*));
typedef int (*call_count_pointer)(void*, unsigned, TAIL(int, const void*));
typedef int (*call_out)(void*, unsigned, TAIL(void*));
typedef int (*call_two_out)(void*, unsigned, TAIL(void*, void*));
typedef int (*call_three)(void*, unsigned, TAIL(const void*, const void*, const void*));
typedef int (*call_three_out)(void*, unsigned, TAIL(void*, void*, void*));
typedef void* (*open_function)(const char*, const char*, void*, ssize_t (*)(void*, void*, ssize_t),
	ssize_t (*)(void*, void*, ssize_t), unsigned long long (*)(void*, unsigned long long, int), int (*)(void*),
	unsigned long long (*)(void*), int (*)(void*, void**, unsigned long long*),
	void (*)(void*, void*, unsigned long long));

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL %d: %s\n", __LINE__, #condition); ++failures; } } while (0)

static struct { unsigned char bytes[65536]; size_t size, position; } file;

static ssize_t read_bytes(void* client, void* buffer, ssize_t size)
{
	(void)client;
	size_t left = file.position < file.size ? file.size - file.position : 0;
	if ((size_t)size > left)
		size = (ssize_t)left;
	memcpy(buffer, file.bytes + file.position, (size_t)size);
	file.position += (size_t)size;
	return size;
}

static ssize_t write_bytes(void* client, void* buffer, ssize_t size)
{
	(void)client;
	if (file.position + (size_t)size > sizeof(file.bytes))
		return -1;
	memcpy(file.bytes + file.position, buffer, (size_t)size);
	file.position += (size_t)size;
	if (file.position > file.size)
		file.size = file.position;
	return size;
}

static unsigned long long seek_bytes(void* client, unsigned long long offset, int whence)
{
	(void)client;
	if (whence == SEEK_CUR)
		offset += file.position;
	else if (whence == SEEK_END)
		offset += file.size;
	return file.position = (size_t)offset;
}

static int close_bytes(void* client) { (void)client; return 0; }
static unsigned long long size_bytes(void* client) { (void)client; return file.size; }
static int map_bytes(void* client, void** base, unsigned long long* size) { (void)client; (void)base; (void)size; return 0; }
static void unmap_bytes(void* client, void* base, unsigned long long size) { (void)client; (void)base; (void)size; }

enum {
	WIDTH = 256, LENGTH = 257, BITS = 258, COMPRESSION = 259, PHOTOMETRIC = 262, DESCRIPTION = 270, SAMPLES = 277,
	ROWS_PER_STRIP = 278, X_RESOLUTION = 282, PLANAR = 284, PAGE_NUMBER = 297, COLOR_MAP = 320, EXTRA_SAMPLES = 338,
	SMIN_SAMPLE_VALUE = 340,
};

int main(void)
{
	void* library = dlopen("/usr/lib/native/libtiff.dylib", RTLD_NOW);
	if (!library) {
		printf("FAIL: %s\n", dlerror());
		return 1;
	}
	open_function open_tiff = (open_function)dlsym(library, "TIFFClientOpen");
	void* set = dlsym(library, "TIFFSetField");
	void* get = dlsym(library, "TIFFGetField");
	int (*write_strip)(void*, unsigned, void*, ssize_t) =
		(int (*)(void*, unsigned, void*, ssize_t))dlsym(library, "TIFFWriteEncodedStrip");
	void (*print)(void*, FILE*, long) = (void (*)(void*, FILE*, long))dlsym(library, "TIFFPrintDirectory");
	void (*close_tiff)(void*) = (void (*)(void*))dlsym(library, "TIFFClose");
	if (!open_tiff || !set || !get || !write_strip || !print || !close_tiff) {
		printf("FAIL: a function is missing\n");
		return 1;
	}
#define OPEN(mode) open_tiff("test", mode, &file, read_bytes, write_bytes, seek_bytes, close_bytes, size_bytes, map_bytes, unmap_bytes)

	static uint16_t red[256], green[256], blue[256];
	for (int i = 0; i < 256; ++i) {
		red[i] = i * 257;
		green[i] = (255 - i) * 257;
		blue[i] = 0x1234;
	}
	const uint16_t unassociated = 2;

	void* tiff = OPEN("w");
	CHECK(tiff != NULL);
	if (!tiff)
		return 1;
	CHECK(((call_int)set)(tiff, WIDTH, 8) == 1);
	CHECK(((call_int)set)(tiff, LENGTH, 2) == 1);
	CHECK(((call_int)set)(tiff, BITS, 8) == 1);
	CHECK(((call_int)set)(tiff, SAMPLES, 2) == 1);
	CHECK(((call_int)set)(tiff, COMPRESSION, 1) == 1);
	CHECK(((call_int)set)(tiff, PHOTOMETRIC, 3) == 1); // a palette
	CHECK(((call_int)set)(tiff, PLANAR, 1) == 1);
	CHECK(((call_int)set)(tiff, ROWS_PER_STRIP, 2) == 1);
	CHECK(((call_double)set)(tiff, X_RESOLUTION, 72.5) == 1);
	CHECK(((call_double)set)(tiff, SMIN_SAMPLE_VALUE, 3.0) == 1);
	CHECK(((call_two_ints)set)(tiff, PAGE_NUMBER, 3, 7) == 1);
	CHECK(((call_pointer)set)(tiff, DESCRIPTION, "fields") == 1);
	CHECK(((call_count_pointer)set)(tiff, EXTRA_SAMPLES, 1, &unassociated) == 1);
	CHECK(((call_three)set)(tiff, COLOR_MAP, red, green, blue) == 1);
	unsigned char pixels[32] = {0};
	CHECK(write_strip(tiff, 0, pixels, sizeof(pixels)) == (int)sizeof(pixels));
	close_tiff(tiff);

	file.position = 0;
	tiff = OPEN("r");
	CHECK(tiff != NULL);
	if (!tiff)
		return 1;
	uint32_t width = 0, rows = 0;
	float resolution = 0;
	double smallest = 0;
	uint16_t page = 0, pages = 0, extra_count = 0;
	const char* description = NULL;
	const uint16_t *extra = NULL, *maps[3] = { NULL, NULL, NULL };
	CHECK(((call_out)get)(tiff, WIDTH, &width) == 1 && width == 8);
	CHECK(((call_out)get)(tiff, ROWS_PER_STRIP, &rows) == 1 && rows == 2);
	CHECK(((call_out)get)(tiff, X_RESOLUTION, &resolution) == 1 && resolution == 72.5f);
	CHECK(((call_out)get)(tiff, SMIN_SAMPLE_VALUE, &smallest) == 1 && smallest == 3);
	CHECK(((call_two_out)get)(tiff, PAGE_NUMBER, &page, &pages) == 1 && page == 3 && pages == 7);
	CHECK(((call_out)get)(tiff, DESCRIPTION, &description) == 1 && description && !strcmp(description, "fields"));
	CHECK(((call_two_out)get)(tiff, EXTRA_SAMPLES, &extra_count, &extra) == 1 && extra_count == 1 && extra && extra[0] == 2);
	CHECK(((call_three_out)get)(tiff, COLOR_MAP, &maps[0], &maps[1], &maps[2]) == 1);
	CHECK(maps[0] && maps[0][255] == 65535 && maps[1] && maps[1][255] == 0 && maps[2] && maps[2][7] == 0x1234);

#ifdef __arm64__
	FILE* out = tmpfile();
	CHECK(out != NULL);
	if (out) {
		print(tiff, out, 0);
		static char text[65536];
		rewind(out);
		const size_t length = fread(text, 1, sizeof(text) - 1, out);
		text[length] = '\0';
		CHECK(strstr(text, "Image Width: 8 Image Length: 2") != NULL);
		CHECK(strstr(text, "ImageDescription: fields") != NULL);
		CHECK(strstr(text, "Page Number: 3-7") != NULL);
		fclose(out);
	}
#else
	(void)print;
#endif
	close_tiff(tiff);

	if (!failures)
		printf("ALL PASS\n");
	return failures != 0;
}
