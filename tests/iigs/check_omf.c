// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Load files: the records and headers of small files that omf_fixtures.py makes, and random damage to them.
#include "iigs_omf.h"
#include "iigs_test.h"

struct input {
	uint8_t *bytes;
	size_t size;
};

static struct input read_input(const char *path)
{
	FILE *file = fopen(path, "rb");
	CHECK(file);
	CHECK(fseek(file, 0, SEEK_END) == 0);
	long size = ftell(file);
	CHECK(size > 0 && size < 0x100000);
	CHECK(fseek(file, 0, SEEK_SET) == 0);
	struct input input = { .size = (size_t)size };
	input.bytes = malloc(input.size);
	CHECK(input.bytes);
	CHECK(fread(input.bytes, 1, input.size, file) == input.size);
	CHECK(fclose(file) == 0);
	return input;
}

static bool library_target(void *context, uint16_t file, uint16_t segment, uint32_t offset,
	uint32_t *target)
{
	const uint32_t *base = context;
	if (file != 2 || segment != 1 || offset > 15)
		return false;
	*target = *base + offset;
	return true;
}

static void omf_contract(void)
{
	struct machine m = machine();
	const struct {
		const char *path;
		uint32_t entry;
		size_t segments;
	} fixtures[] = {
		{"all-records.omf", 0x024003, 9},
		{"version1.omf", 0x026000, 1},
		{"express.omf", 0x036000, 2},
	};
	uint32_t available = summary(&m, 0x1b);
	for (size_t fixture = 0; fixture < sizeof(fixtures) / sizeof(*fixtures); ++fixture) {
		struct input input = read_input(fixtures[fixture].path);
		struct iigs_omf_error error;
		struct iigs_omf *file = iigs_omf_parse(input.bytes, input.size, &error);
		if (!file)
			fprintf(stderr, "%s:%zu: %s\n", fixtures[fixture].path, error.offset, error.message);
		CHECK(file);
		CHECK(iigs_omf_count(file) == fixtures[fixture].segments);
		struct iigs_omf_image image;
		CHECK(iigs_omf_load(file, m.mm, m.id, &image, &error));
		CHECK(image.entry == fixtures[fixture].entry);
		uint8_t *ram = m.memory->ram;
		if (fixture == 0) {
			static const uint8_t expected[44] = {
				0x12, 0x40, 0x02, 0x04, 0x71, 0x03, 0x19, 0x40, 0x05, 0x71, 0x03,
				0x02, 0x00, 0x30, 0x80, 0x06, 0x40, 0x07, 0x00, 0x08, 0x71, 0x03,
				0x09, 0x71, 0x03, 0x00, 0x0b, 0x40, 0x02,
			};
			CHECK(memcmp(ram + 0x024000, expected, sizeof(expected)) == 0);
			CHECK(image.direct_page == 0x1000 && image.stack == 0x12ff);
			CHECK(memcmp(ram + 0x1000, "DP\0", 3) == 0);
			CHECK(ram[0x045000] == 0x6b && image.segments[4].address == 0);
			CHECK(iigs_read(ram + 0x059008, 2) == m.id);
			CHECK(iigs_read(ram + 0x059012, 4) == (IIGS_JUMP_LOAD_VECTOR << 8 | 0x22));
			/* The JSL of the entry for the dynamic segment runs, and the segment is loaded. */
			uint32_t target;
			CHECK(!iigs_omf_jump(m.mm, &image, 0x059013, &target, &error));
			CHECK(iigs_omf_jump(m.mm, &image, 0x059012, &target, &error) && target == 0x058000);
			CHECK(ram[0x058000] == 0x6b && image.segments[4].address == 0x058000);
			CHECK(iigs_read(ram + 0x059012, 4) == 0x0580005c);
			CHECK(iigs_omf_unload_segment(m.mm, &image, 4));
			CHECK(iigs_read(ram + 0x059012, 4) == (IIGS_JUMP_LOAD_VECTOR << 8 | 0x22));
			CHECK(image.segments[6].handle == 0);
			CHECK(image.segments[7].address >> 16 == 6);
			CHECK((image.segments[8].address & 0xffffu) == 0x3200);
		} else if (fixture == 1) {
			CHECK(memcmp(ram + image.entry, "\x42\xa0\x6b", 3) == 0);
			CHECK(image.stack - image.direct_page == 4095);
		} else {
			CHECK(iigs_omf_segment(file, 0)->express);
			CHECK(!image.segments[0].address);
			CHECK(ram[image.entry] == 0x6b);
		}
		iigs_omf_unload(m.mm, &image);
		CHECK(summary(&m, 0x1b) == available);
		iigs_omf_free(file);
		free(input.bytes);
	}
	struct input input = read_input("external.omf");
	struct iigs_omf_error error;
	struct iigs_omf *file = iigs_omf_parse(input.bytes, input.size, &error);
	CHECK(file);
	struct iigs_omf_image image;
	CHECK(!iigs_omf_load(file, m.mm, m.id, &image, &error));
	CHECK(strstr(error.message, "library"));
	CHECK(!image.segments);
	CHECK(summary(&m, 0x1b) == available);
	uint32_t library = 0x073fa0;
	uint32_t library_handle;
	CHECK(iigs_mm_allocate(m.mm, 16, m.id, IIGS_MM_ADDRESS, library, &library_handle) == 0);
	struct iigs_omf_libraries resolver = { .context = &library, .resolve = library_target };
	CHECK(iigs_omf_load_resolved(file, m.mm, m.id, resolver, &image, &error));
	CHECK(iigs_read(m.memory->ram + image.segments[0].address, 3) == 0x073fa0);
	iigs_omf_unload(m.mm, &image);
	CHECK(iigs_mm_dispose(m.mm, library_handle) == 0);
	CHECK(summary(&m, 0x1b) == available);
	iigs_omf_free(file);
	free(input.bytes);
	destroy(&m);
}

static void omf_compat(void)
{
	static const struct {
		const char *path;
		uint16_t kind;
		uint8_t data;
	} cases[] = {
		{"v2-flags.omf", IIGS_OMF_PRIVATE | IIGS_OMF_DATA, 'V'},
		{"v1-padding.omf", IIGS_OMF_PRIVATE | IIGS_OMF_DATA, 'L'},
		{"v2-padding.omf", IIGS_OMF_DATA, 'R'},
		{"v1-short.omf", IIGS_OMF_PRIVATE | IIGS_OMF_DATA, 'L'},
		{"multiple-dp.omf", IIGS_OMF_DP_STACK, 'D'},
	};
	struct machine m = machine();
	uint32_t available = summary(&m, 0x1b);
	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		struct input input = read_input(cases[i].path);
		struct iigs_omf_error error;
		struct iigs_omf *file = iigs_omf_parse(input.bytes, input.size, &error);
		if (!file)
			fprintf(stderr, "%s:%zu: %s\n", cases[i].path, error.offset, error.message);
		CHECK(file);
		CHECK(iigs_omf_segment(file, 0)->kind == IIGS_OMF_CODE);
		CHECK(iigs_omf_segment(file, 1)->kind == cases[i].kind);
		struct iigs_omf_image image;
		CHECK(iigs_omf_load(file, m.mm, m.id, &image, &error));
		CHECK(image.entry == 0x028000 && m.memory->ram[image.entry] == 0xdb);
		uint32_t data = image.segments[1].address;
		CHECK(data && m.memory->ram[data] == cases[i].data);
		if (cases[i].kind == IIGS_OMF_DP_STACK) {
			CHECK(image.count == 3 && image.segments[2].address == 0x004000);
			CHECK(data < 0xc000 && data != 0x004000 && (data & 255) == 0);
			CHECK(image.direct_page == data && image.stack == data + 511);
			CHECK(m.memory->ram[0x004000] == 'S' && m.memory->ram[0x004001] == 0);
		}
		iigs_omf_unload(m.mm, &image);
		CHECK(summary(&m, 0x1b) == available);
		iigs_omf_free(file);
		if (strcmp(cases[i].path, "v1-short.omf") == 0) {
			CHECK(!iigs_omf_parse(input.bytes, input.size - 1, &error));
			CHECK(strcmp(error.message, "missing END record") == 0);
			iigs_write(input.bytes + 512, 4, 2);
			CHECK(!iigs_omf_parse(input.bytes, input.size, &error));
			CHECK(strcmp(error.message, "invalid segment file length") == 0);
		}
		if (strcmp(cases[i].path, "v2-padding.omf") == 0)
			CHECK(!iigs_omf_parse(input.bytes, input.size - 1, &error));
		free(input.bytes);
	}
	destroy(&m);
}

static void fuzz(unsigned count)
{
	static const char *const paths[] = {"all-records.omf", "version1.omf", "express.omf", "external.omf"};
	struct input inputs[4];
	for (unsigned i = 0; i < 4; ++i)
		inputs[i] = read_input(paths[i]);
	uint32_t seeds[] = {0x25d81fa3, 0x3c6ef372, 0x85ebca6b, 0xfdab3b9e};
	struct machine m = machine();
	unsigned valid = 0, rejected = 0, loads = 0;
	for (unsigned i = 0; i < count; ++i) {
		const struct input *source = &inputs[i % 4];
		uint32_t *seed = &seeds[i % 4];
		uint8_t bytes[2048];
		CHECK(source->size + 32 <= sizeof(bytes));
		memcpy(bytes, source->bytes, source->size);
		size_t length = source->size;
		unsigned style = (i / 4) % 4;
		if (style == 0) {
			length = random_value(seed) % length;
		} else if (style == 1) {
			size_t tail = 1u + random_value(seed) % 32;
			for (size_t j = 0; j < tail; ++j)
				bytes[length + j] = (uint8_t)random_value(seed);
			length += tail;
		} else {
			unsigned edits = (style == 2) ? 1u : 2u + random_value(seed) % 8;
			for (unsigned edit = 0; edit < edits; ++edit) {
				size_t at = random_value(seed) % length;
				bytes[at] ^= (uint8_t)(1u + random_value(seed) % 255);
			}
		}
		struct iigs_omf_error error;
		struct iigs_omf *file = iigs_omf_parse(bytes, length, &error);
		if (!file) {
			++rejected;
			CHECK(error.message);
			continue;
		}
		++valid;
		struct iigs_omf_image image;
		if (iigs_omf_load(file, m.mm, m.id, &image, &error)) {
			++loads;
			iigs_omf_unload(m.mm, &image);
		} else {
			CHECK(error.message);
		}
		iigs_omf_free(file);
	}
	for (unsigned i = 0; i < 4; ++i)
		free(inputs[i].bytes);
	destroy(&m);
	printf("%u mutations, %u parsed, %u rejected, %u loaded\n", count, valid, rejected, loads);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	if (strcmp(argv[1], "contract") == 0) {
		omf_contract();
	} else if (strcmp(argv[1], "compat") == 0) {
		omf_compat();
	} else if (strcmp(argv[1], "fuzz") == 0) {
		fuzz(5000);
	} else if (strcmp(argv[1], "fuzz-long") == 0) {
		fuzz(200000);
	} else {
		CHECK(false);
	}
	return 0;
}
