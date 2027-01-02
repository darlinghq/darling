/*
 * Copyright (C) 2027 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A program's own FILE passed to functions of the host's libraries: what the program has buffered, the position before,
 * during and after the call, functions that keep the FILE, reading and writing, FILEs without a descriptor, failing ones,
 * and no descriptor left open. Each part runs in a child process, so that all of them report.
 *
 * The functions and their use are those of the libraries' public documentation. With an argument only that part runs.
 */

#include <dlfcn.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <jpeglib.h>
#include <png.h>
#include <tiffio.h>
#include <X11/Xcursor/Xcursor.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL %d: %s\n", __LINE__, #condition); ++failures; } } while (0)
#define SKIPPED 77

static void* library;

static int open_library(const char* name)
{
	char path[128];
	snprintf(path, sizeof(path), "/usr/lib/native/lib%s.dylib", name);
	if (access(path, R_OK) != 0)
		return 0;
	library = dlopen(path, RTLD_NOW);
	if (!library) {
		printf("FAIL: %s\n", dlerror());
		exit(1);
	}
	return 1;
}

static void* function(const char* name)
{
	void* address = dlsym(library, name);
	if (!address) {
		printf("FAIL: no %s\n", name);
		exit(1);
	}
	return address;
}
#define FUNCTION(name) __typeof__(&name) p_##name = (__typeof__(&name))function(#name)

static int open_descriptors(void)
{
	int count = 0;
	for (int i = 0; i < 256; ++i)
		count += fcntl(i, F_GETFD) != -1;
	return count;
}

static off_t size_of(FILE* file)
{
	struct stat status;
	return fstat(fileno(file), &status) == 0 ? status.st_size : -1;
}

// A FILE without a descriptor: funopen() on a buffer
struct memory { char bytes[65536]; size_t size, position; int fail; };

static int memory_read(void* cookie, char* buffer, int size)
{
	struct memory* m = cookie;
	const size_t left = m->size - m->position;
	if (m->fail)
		return -1;
	if ((size_t)size > left)
		size = (int)left;
	memcpy(buffer, m->bytes + m->position, (size_t)size);
	m->position += (size_t)size;
	return size;
}

static int memory_write(void* cookie, const char* buffer, int size)
{
	struct memory* m = cookie;
	if (m->fail || m->position + (size_t)size > sizeof(m->bytes))
		return -1;
	memcpy(m->bytes + m->position, buffer, (size_t)size);
	m->position += (size_t)size;
	if (m->position > m->size)
		m->size = m->position;
	return size;
}

static fpos_t memory_seek(void* cookie, fpos_t offset, int whence)
{
	struct memory* m = cookie;
	m->position = (size_t)(offset + (whence == SEEK_CUR ? (fpos_t)m->position : whence == SEEK_END ? (fpos_t)m->size : 0));
	return (fpos_t)m->position;
}

static FILE* open_memory(struct memory* m)
{
	return funopen(m, memory_read, memory_write, memory_seek, NULL);
}

// --- libtiff: a FILE written to during the call ---

static int test_tiff(void)
{
	if (!open_library("tiff"))
		return SKIPPED;
	FUNCTION(TIFFFdOpen);
	FUNCTION(TIFFClose);
	FUNCTION(TIFFPrintDirectory);
	// a small file, written by hand, as TIFFSetField is variadic
	static const unsigned char bytes[] = {
		'I', 'I', 42, 0, 8, 0, 0, 0, 8, 0,
		0, 1, 3, 0, 1, 0, 0, 0, 8, 0, 0, 0,       // ImageWidth 8
		1, 1, 3, 0, 1, 0, 0, 0, 2, 0, 0, 0,       // ImageLength 2
		2, 1, 3, 0, 1, 0, 0, 0, 8, 0, 0, 0,       // BitsPerSample 8
		3, 1, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,       // Compression none
		6, 1, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,       // Photometric min-is-black
		17, 1, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0,      // StripOffsets 0
		22, 1, 3, 0, 1, 0, 0, 0, 2, 0, 0, 0,      // RowsPerStrip 2
		23, 1, 4, 0, 1, 0, 0, 0, 16, 0, 0, 0,     // StripByteCounts 16
		0, 0, 0, 0,
	};
	FILE* image = tmpfile();
	CHECK(image && fwrite(bytes, 1, sizeof(bytes), image) == sizeof(bytes) && fflush(image) == 0);
	rewind(image);
	TIFF* tiff = p_TIFFFdOpen(dup(fileno(image)), "test", "r"); // TIFFClose closes the descriptor
	CHECK(tiff != NULL);
	fclose(image);
	if (!tiff)
		return failures;

	static char text[65536];
	FILE* out = tmpfile();
	CHECK(out != NULL);
	p_TIFFPrintDirectory(tiff, out, 0);
	const int descriptors = open_descriptors();
	rewind(out);
	CHECK(ftruncate(fileno(out), 0) == 0);
	fprintf(out, "before\n"); // stays in the program's buffer
	p_TIFFPrintDirectory(tiff, out, 0);
	const long middle = ftell(out);
	fprintf(out, "after\n");
	rewind(out);
	size_t length = fread(text, 1, sizeof(text) - 1, out);
	text[length] = '\0';
	CHECK(!strncmp(text, "before\nTIFF Directory", 21));
	CHECK(strstr(text, "Image Width: 8 Image Length: 2") != NULL);
	CHECK(length > 6 && !strcmp(text + length - 6, "after\n") && middle == (long)length - 6);
	for (int i = 0; i < 20; ++i)
		p_TIFFPrintDirectory(tiff, out, 0);
	CHECK(open_descriptors() == descriptors);
	CHECK(fclose(out) == 0);

	struct memory* m = calloc(1, sizeof(*m));
	out = open_memory(m);
	CHECK(out != NULL);
	p_TIFFPrintDirectory(tiff, out, 0);
	CHECK(fclose(out) == 0);
	CHECK(strstr(m->bytes, "Image Width: 8 Image Length: 2") != NULL);

	// one that cannot be written
	memset(m, 0, sizeof(*m));
	m->fail = 1;
	out = open_memory(m);
	setvbuf(out, NULL, _IONBF, 0);
	p_TIFFPrintDirectory(tiff, out, 0);
	CHECK(ferror(out) && m->size == 0);
	fclose(out);
	out = fopen("/dev/null", "r");
	p_TIFFPrintDirectory(tiff, out, 0);
	CHECK(ferror(out));
	fclose(out);
	free(m);
	p_TIFFClose(tiff);
	return failures;
}

// --- libpng: a FILE that is kept ---

enum { PNG_SIDE = 16 };

static void write_png(FILE* file)
{
	FUNCTION(png_create_write_struct);
	FUNCTION(png_create_info_struct);
	FUNCTION(png_destroy_write_struct);
	FUNCTION(png_init_io);
	FUNCTION(png_get_io_ptr);
	FUNCTION(png_set_IHDR);
	FUNCTION(png_write_info);
	FUNCTION(png_write_row);
	FUNCTION(png_write_end);
	png_structp png = p_png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = p_png_create_info_struct(png);
	CHECK(png && info);
	p_png_init_io(png, file);
	CHECK(p_png_get_io_ptr(png) == file);
	p_png_set_IHDR(png, info, PNG_SIDE, PNG_SIDE, 8, PNG_COLOR_TYPE_GRAY, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
		PNG_FILTER_TYPE_DEFAULT);
	p_png_write_info(png, info);
	for (int y = 0; y < PNG_SIDE; ++y) {
		unsigned char row[PNG_SIDE];
		for (int x = 0; x < PNG_SIDE; ++x)
			row[x] = (unsigned char)(y * PNG_SIDE + x);
		p_png_write_row(png, row);
	}
	p_png_write_end(png, info);
	p_png_destroy_write_struct(&png, &info);
}

static void read_png(FILE* file)
{
	FUNCTION(png_create_read_struct);
	FUNCTION(png_create_info_struct);
	FUNCTION(png_destroy_read_struct);
	FUNCTION(png_init_io);
	FUNCTION(png_read_info);
	FUNCTION(png_get_image_width);
	FUNCTION(png_read_row);
	FUNCTION(png_read_end);
	png_structp png = p_png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = p_png_create_info_struct(png);
	CHECK(png && info);
	p_png_init_io(png, file);
	p_png_read_info(png, info);
	CHECK(p_png_get_image_width(png, info) == PNG_SIDE);
	int wrong = 0;
	for (int y = 0; y < PNG_SIDE; ++y) {
		unsigned char row[PNG_SIDE];
		p_png_read_row(png, row, NULL);
		for (int x = 0; x < PNG_SIDE; ++x)
			wrong += row[x] != (unsigned char)(y * PNG_SIDE + x);
	}
	CHECK(wrong == 0);
	p_png_read_end(png, NULL);
	p_png_destroy_read_struct(&png, &info, NULL);
}

static void png_between_text(FILE* file)
{
	char line[16] = "";
	fprintf(file, "before\n");
	write_png(file);
	fprintf(file, "between\n");
	write_png(file);
	fprintf(file, "after\n");
	rewind(file);
	CHECK(fgets(line, sizeof(line), file) && !strcmp(line, "before\n"));
	read_png(file);
	CHECK(fgets(line, sizeof(line), file) && !strcmp(line, "between\n"));
	read_png(file);
	CHECK(fgets(line, sizeof(line), file) && !strcmp(line, "after\n"));
	CHECK(fgetc(file) == EOF && feof(file));
}

static int test_png(void)
{
	if (!open_library("png"))
		return SKIPPED;
	FILE* file = tmpfile();
	png_between_text(file);
	const int descriptors = open_descriptors();
	fclose(file);
	for (int i = 0; i < 20; ++i) { // the C library uses the memory of a closed FILE for the next one
		file = tmpfile();
		png_between_text(file);
		CHECK(open_descriptors() == descriptors);
		fclose(file);
	}
	struct memory* m = calloc(1, sizeof(*m));
	file = open_memory(m);
	png_between_text(file);
	fclose(file);
	free(m);
	return failures;
}

static int test_png_image(void)
{
	if (!open_library("png"))
		return SKIPPED;
	FUNCTION(png_image_write_to_stdio);
	FUNCTION(png_image_begin_read_from_stdio);
	FUNCTION(png_image_finish_read);
	unsigned char pixels[PNG_SIDE * PNG_SIDE], back[PNG_SIDE * PNG_SIDE] = {0};
	for (size_t i = 0; i < sizeof(pixels); ++i)
		pixels[i] = (unsigned char)i;
	png_image image = { .version = PNG_IMAGE_VERSION, .width = PNG_SIDE, .height = PNG_SIDE, .format = PNG_FORMAT_GRAY };
	FILE* file = tmpfile();
	fprintf(file, "before\n");
	CHECK(p_png_image_write_to_stdio(&image, file, 0, pixels, PNG_SIDE, NULL) != 0);
	fprintf(file, "after\n");
	CHECK(fseek(file, 7, SEEK_SET) == 0);
	png_image input = { .version = PNG_IMAGE_VERSION };
	CHECK(p_png_image_begin_read_from_stdio(&input, file) != 0);
	CHECK(input.width == PNG_SIDE && input.height == PNG_SIDE);
	input.format = PNG_FORMAT_GRAY;
	CHECK(p_png_image_finish_read(&input, NULL, back, PNG_SIDE, NULL) != 0);
	CHECK(!memcmp(pixels, back, sizeof(pixels)));
	fclose(file);

	file = fopen("/dev/null", "r"); // cannot be written
	png_image failing = { .version = PNG_IMAGE_VERSION, .width = PNG_SIDE, .height = PNG_SIDE, .format = PNG_FORMAT_GRAY };
	CHECK(p_png_image_write_to_stdio(&failing, file, 0, pixels, PNG_SIDE, NULL) == 0);
	fclose(file);
	return failures;
}

// --- libjpeg: a FILE that is kept and read ahead of ---

static void write_jpeg(FILE* file)
{
	FUNCTION(jpeg_std_error);
	FUNCTION(jpeg_CreateCompress);
	FUNCTION(jpeg_stdio_dest);
	FUNCTION(jpeg_set_defaults);
	FUNCTION(jpeg_start_compress);
	FUNCTION(jpeg_write_scanlines);
	FUNCTION(jpeg_finish_compress);
	FUNCTION(jpeg_destroy_compress);
	struct jpeg_compress_struct jpeg;
	struct jpeg_error_mgr error;
	memset(&jpeg, 0, sizeof(jpeg));
	jpeg.err = p_jpeg_std_error(&error);
	p_jpeg_CreateCompress(&jpeg, JPEG_LIB_VERSION, sizeof(jpeg));
	p_jpeg_stdio_dest(&jpeg, file);
	jpeg.image_width = 40;
	jpeg.image_height = 24;
	jpeg.input_components = 1;
	jpeg.in_color_space = JCS_GRAYSCALE;
	p_jpeg_set_defaults(&jpeg);
	p_jpeg_start_compress(&jpeg, TRUE);
	unsigned char samples[40];
	memset(samples, 90, sizeof(samples));
	JSAMPROW rows[1] = { samples };
	for (int y = 0; y < 24; ++y)
		p_jpeg_write_scanlines(&jpeg, rows, 1);
	p_jpeg_finish_compress(&jpeg);
	p_jpeg_destroy_compress(&jpeg);
}

static void read_jpeg(FILE* file)
{
	FUNCTION(jpeg_std_error);
	FUNCTION(jpeg_CreateDecompress);
	FUNCTION(jpeg_stdio_src);
	FUNCTION(jpeg_read_header);
	FUNCTION(jpeg_start_decompress);
	FUNCTION(jpeg_read_scanlines);
	FUNCTION(jpeg_finish_decompress);
	FUNCTION(jpeg_destroy_decompress);
	struct jpeg_decompress_struct jpeg;
	struct jpeg_error_mgr error;
	memset(&jpeg, 0, sizeof(jpeg));
	jpeg.err = p_jpeg_std_error(&error);
	p_jpeg_CreateDecompress(&jpeg, JPEG_LIB_VERSION, sizeof(jpeg));
	p_jpeg_stdio_src(&jpeg, file);
	// twice, with the same source: nothing of the small file is left in its buffer, and the file is rewound in between
	for (int pass = 0; pass < 2; ++pass) {
		CHECK(p_jpeg_read_header(&jpeg, TRUE) == JPEG_HEADER_OK);
		CHECK(jpeg.image_width == 40 && jpeg.image_height == 24);
		p_jpeg_start_decompress(&jpeg);
		int wrong = 0;
		for (int y = 0; y < 24; ++y) {
			unsigned char samples[40] = {0};
			JSAMPROW rows[1] = { samples };
			wrong += p_jpeg_read_scanlines(&jpeg, rows, 1) != 1 || samples[0] < 85 || samples[39] > 95;
		}
		CHECK(wrong == 0);
		p_jpeg_finish_decompress(&jpeg);
		rewind(file);
	}
	p_jpeg_destroy_decompress(&jpeg);
}

static int test_jpeg(void)
{
	if (!open_library("jpeg"))
		return SKIPPED;
	int descriptors = 0;
	for (int i = 0; i < 10; ++i) {
		FILE* file = tmpfile();
		write_jpeg(file);
		// jpeg_finish_compress() leaves the image in the file, not in a buffer
		CHECK(size_of(file) > 100 && size_of(file) == ftello(file));
		rewind(file);
		read_jpeg(file);
		if (i == 0)
			descriptors = open_descriptors();
		CHECK(open_descriptors() == descriptors);
		fclose(file);
	}
	struct memory* m = calloc(1, sizeof(*m));
	FILE* file = open_memory(m);
	write_jpeg(file);
	rewind(file);
	read_jpeg(file);
	fclose(file);
	free(m);
	return failures;
}

// --- libXcursor: a FILE it seeks in ---

static int test_xcursor(void)
{
	if (!open_library("Xcursor"))
		return SKIPPED;
	FUNCTION(XcursorFileSaveImages);
	FUNCTION(XcursorFileLoadAllImages);
	FUNCTION(XcursorFileLoadImage);
	FUNCTION(XcursorImagesDestroy);
	FUNCTION(XcursorImageDestroy);
	// a cursor file as its documentation describes: a header, a table of contents and one image of 2 by 2 pixels
	uint32_t words[] = { // little-endian in the file
		0x72756358, 16, 0x10000, 1,
		0xfffd0002, 24, 28,
		36, 0xfffd0002, 24, 1, 2, 2, 1, 0, 50,
		0xff112233, 0xff445566, 0xff778899, 0xffaabbcc,
	};
	for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); ++i)
		words[i] = OSSwapHostToLittleInt32(words[i]);
	FILE* file = tmpfile();
	CHECK(fwrite(words, 1, sizeof(words), file) == sizeof(words));
	rewind(file);
	XcursorImage* image = p_XcursorFileLoadImage(file, 24);
	CHECK(image && image->width == 2 && image->height == 2 && image->xhot == 1 && image->delay == 50);
	CHECK(image && image->pixels && image->pixels[0] == 0xff112233 && image->pixels[3] == 0xffaabbcc);
	if (image)
		p_XcursorImageDestroy(image);
	rewind(file);
	XcursorImages* images = p_XcursorFileLoadAllImages(file);
	CHECK(images && images->nimage == 1);
	if (images) {
		FILE* copy = tmpfile();
		fprintf(copy, "x"); // the library writes at the position the program left, and seeks nowhere
		rewind(copy);
		CHECK(p_XcursorFileSaveImages(copy, images) != 0);
		rewind(copy);
		uint32_t head[4] = {0};
		CHECK(fread(head, 1, sizeof(head), copy) == sizeof(head) && head[0] == words[0] && head[3] == words[3]);
		rewind(copy);
		XcursorImage* again = p_XcursorFileLoadImage(copy, 24);
		CHECK(again && again->pixels && again->pixels[2] == 0xff778899);
		if (again)
			p_XcursorImageDestroy(again);
		fclose(copy);
		p_XcursorImagesDestroy(images);
	}
	fclose(file);
	return failures;
}

// --- libxkbcommon: a FILE whose descriptor is mapped ---

static int test_xkbcommon(void)
{
	if (!open_library("xkbcommon"))
		return SKIPPED;
	void* (*context_new)(int) = (void* (*)(int))function("xkb_context_new");
	void (*context_unref)(void*) = (void (*)(void*))function("xkb_context_unref");
	void* (*keymap_from_file)(void*, FILE*, int, int) = (void* (*)(void*, FILE*, int, int))function("xkb_keymap_new_from_file");
	void (*keymap_unref)(void*) = (void (*)(void*))function("xkb_keymap_unref");
	unsigned (*max_keycode)(void*) = (unsigned (*)(void*))function("xkb_keymap_max_keycode");
	void* (*compose_from_file)(void*, FILE*, const char*, int, int) =
		(void* (*)(void*, FILE*, const char*, int, int))function("xkb_compose_table_new_from_file");
	void (*compose_unref)(void*) = (void (*)(void*))function("xkb_compose_table_unref");
	void* context = context_new(1 | 2); // no include paths, no environment
	CHECK(context != NULL);
	const int descriptors = open_descriptors();
	FILE* file = tmpfile();
	fputs("xkb_keymap {\n"
		"xkb_keycodes \"k\" { minimum = 8; maximum = 20; <AE01> = 10; };\n"
		"xkb_types \"t\" { type \"ONE_LEVEL\" { modifiers = none; level_name[Level1] = \"Any\"; }; };\n"
		"xkb_compatibility \"c\" { };\n"
		"xkb_symbols \"s\" { key <AE01> { [ 1 ] }; };\n"
		"};\n", file);
	fflush(file);
	void* keymap = keymap_from_file(context, file, 1, 0);
	CHECK(keymap != NULL);
	if (keymap) {
		CHECK(max_keycode(keymap) >= 10);
		keymap_unref(keymap);
	}
	fclose(file);

	file = tmpfile();
	fputs("<a> <b> : \"x\"\n", file);
	fflush(file);
	void* table = compose_from_file(context, file, "C", 1, 0);
	CHECK(table != NULL);
	if (table)
		compose_unref(table);
	fclose(file);

	// without a descriptor there is nothing to map: an error, not a crash
	struct memory* m = calloc(1, sizeof(*m));
	file = open_memory(m);
	CHECK(keymap_from_file(context, file, 1, 0) == NULL);
	fclose(file);
	free(m);
	CHECK(open_descriptors() == descriptors);
	context_unref(context);
	return failures;
}

// --- libxkbfile ---

static int test_xkbfile(void)
{
	if (!open_library("xkbfile"))
		return SKIPPED;
	void* (*create)(void) = (void* (*)(void))function("XkbRF_Create");
	int (*load)(FILE*, void*) = (int (*)(FILE*, void*))function("XkbRF_LoadRules");
	void (*destroy)(void*, int) = (void (*)(void*, int))function("XkbRF_Free");
	void* rules = create();
	CHECK(rules != NULL);
	static const char text[] = "! model = keycodes\n  * = evdev\n";
	FILE* file = tmpfile();
	fputs(text, file);
	rewind(file);
	CHECK(load(file, rules) != 0);
	CHECK(ftell(file) == (long)strlen(text)); // read to the end
	fclose(file);
	destroy(rules, 1);
	return failures;
}

// --- FFmpeg ---

static int test_avformat(void)
{
	if (!open_library("avformat"))
		return SKIPPED;
	int (*available)(void) = (int (*)(void))function("darling_avformat_available");
	if (!available())
		return SKIPPED;
	void (*hex_dump)(FILE*, const uint8_t*, int) = (void (*)(FILE*, const uint8_t*, int))function("av_hex_dump");
	FILE* file = tmpfile();
	char text[256] = "";
	fprintf(file, "before\n");
	hex_dump(file, (const uint8_t*)"Darling", 7);
	rewind(file);
	text[fread(text, 1, sizeof(text) - 1, file)] = '\0';
	CHECK(!strncmp(text, "before\n", 7) && strstr(text, "44 61 72 6c 69 6e 67") && strstr(text, "Darling"));
	fclose(file);
	return failures;
}

static const struct { const char* name; int (*run)(void); } parts[] = {
	{ "tiff", test_tiff }, { "png", test_png }, { "png_image", test_png_image }, { "jpeg", test_jpeg },
	{ "Xcursor", test_xcursor }, { "xkbcommon", test_xkbcommon }, { "xkbfile", test_xkbfile }, { "avformat", test_avformat },
};

int main(int argc, char** argv)
{
	int failed = 0;
	for (size_t i = 0; i < sizeof(parts) / sizeof(*parts); ++i) {
		if (argc > 1 && strcmp(argv[1], parts[i].name))
			continue;
		fflush(stdout);
		const pid_t child = fork();
		if (child == 0) {
			const int result = parts[i].run();
			fflush(stdout);
			_exit(result == SKIPPED ? SKIPPED : result != 0);
		}
		int status = 0;
		if (child < 0)
			return 1;
		pid_t ended = 0;
		for (int tenths = 0; tenths < 300 && ended == 0; ++tenths) {
			ended = waitpid(child, &status, WNOHANG);
			if (ended == 0)
				usleep(100000);
		}
		if (ended == 0) { // it hangs, in code of the host where only this ends it
			kill(child, SIGKILL);
			ended = waitpid(child, &status, 0);
		}
		if (ended != child)
			return 1;
		if (WIFSIGNALED(status))
			printf("%s: FAIL: signal %d\n", parts[i].name, WTERMSIG(status));
		else
			printf("%s: %s\n", parts[i].name, WEXITSTATUS(status) == 0 ? "ok" : WEXITSTATUS(status) == SKIPPED ? "skipped" : "FAIL");
		failed += WIFSIGNALED(status) || (WEXITSTATUS(status) != 0 && WEXITSTATUS(status) != SKIPPED);
	}
	if (!failed)
		printf("ALL PASS\n");
	return failed != 0;
}
