/* Copyright (C) 2026 Lubos Dolezel. */
#include "emu/emu_hostlib.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/frame.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

static const struct emu_hl_library* load_provider(const char* path, const char* symbol, const char* group,
	const char* soname)
{
	void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!handle) {
		fprintf(stderr, "%s\n", dlerror());
		exit(1);
	}
	void* address = dlsym(handle, symbol);
	CHECK(address);
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* fn = emu_hl_find_provider(symbol, address, &lib);
	if (soname) {
		CHECK(fn && lib);
		CHECK(strcmp(lib->name, group) == 0);
		CHECK(strstr(lib->soname, soname) != NULL);
	} else {
		CHECK(!fn && !lib);
	}
	dlclose(handle);
	return lib;
}

static void check_layout(const struct emu_hl_library* lib, const char* name, size_t size,
	const char* field, size_t offset)
{
	int index = emu_hl_type_named(lib, name);
	CHECK(index >= 0);
	const struct emu_hl_type* type = &lib->types[index];
	CHECK(type->size[EMU_HL_ABI_X86_64] == size);
	for (uint32_t i = 0; i < type->count; i++) {
		const struct emu_hl_field* member = &lib->fields[type->first + i];
		if (strcmp(emu_hl_name(lib, member->name), field) == 0) {
			CHECK(member->offset_bits[EMU_HL_ABI_X86_64] == 8 * offset);
			return;
		}
	}
	fprintf(stderr, "%s.%s missing from %s\n", name, field, lib->soname);
	exit(1);
}

int main(int argc, char** argv)
{
	CHECK(argc == 8);
	static const char* codecs[] = {"libavcodec.so.60", "libavcodec.so.61",
		"libavcodec.so.62", "libavcodec.so.63"};
	CHECK(LIBAVCODEC_VERSION_MAJOR >= 60 && LIBAVCODEC_VERSION_MAJOR <= 63);
	for (size_t i = 0; i < sizeof(codecs) / sizeof(codecs[0]); i++) {
		const struct emu_hl_library* lib = load_provider(argv[i + 1], "avcodec_version", "ffmpeg", codecs[i]);
		if (i + 60 == LIBAVCODEC_VERSION_MAJOR) {
			check_layout(lib, "struct AVFrame", sizeof(AVFrame), "format", offsetof(AVFrame, format));
			check_layout(lib, "struct AVCodecContext", sizeof(AVCodecContext), "sample_rate", offsetof(AVCodecContext, sample_rate));
			check_layout(lib, "struct AVFormatContext", sizeof(AVFormatContext), "streams", offsetof(AVFormatContext, streams));
		}
	}
	const struct emu_hl_library* jpeg8 = load_provider(argv[5], "jpeg_CreateDecompress", "jpeg", "libjpeg.so.8");
	const struct emu_hl_library* jpeg62 = load_provider(argv[6], "jpeg_CreateDecompress", "jpeg", "libjpeg.so.62");
	CHECK(JPEG_LIB_VERSION == 62 || JPEG_LIB_VERSION == 80);
	check_layout(JPEG_LIB_VERSION == 62 ? jpeg62 : jpeg8, "struct jpeg_decompress_struct",
		sizeof(struct jpeg_decompress_struct), "output_scanline", offsetof(struct jpeg_decompress_struct, output_scanline));
	load_provider(argv[7], "avcodec_version", "ffmpeg", NULL);
	printf("PASS FFmpeg %u and JPEG %u layouts, and ELF provider selection for all media ABIs\n",
		LIBAVCODEC_VERSION_MAJOR, JPEG_LIB_VERSION);
	return 0;
}
