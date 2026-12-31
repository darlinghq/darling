// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// Runs the public single-step tests of the 65C816 (https://github.com/SingleStepTests/65816, MIT), which are not part of
// Darling: the argument is the folder "v1" of a copy. Registers, memory and the number of cycles must be right after every
// instruction. Without the folder the test is skipped.
#include "iigs_machine.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <zlib.h>

enum { LINE_SIZE = 2 * 1024 * 1024, MAX_CELLS = 65536 };
enum { PC, S, P, A, X, Y, DBR, DIRECT, PBR, E, FIELD_COUNT };
static const char *const fields[] = {"pc", "s", "p", "a", "x", "y", "dbr", "d", "pbr", "e"};
static const uint32_t limits[] = {65535, 65535, 255, 65535, 65535, 65535, 255, 65535, 255, 1};

struct parser {
	const char *cursor;
	bool failed;
};

struct cell {
	uint32_t address;
	uint8_t value;
};

struct state {
	uint32_t reg[FIELD_COUNT];
	size_t count;
	struct cell cells[MAX_CELLS];
};

struct fixture {
	char name[64];
	struct state initial, final;
	uint64_t cycles;
};

struct test_memory {
	struct iigs_memory memory;
	bool dirty[IIGS_PAGE_COUNT];
	uint16_t pages[IIGS_PAGE_COUNT];
	size_t count;
};

struct counts {
	uint64_t cases, failed, differences, errors;
};

static char peek(struct parser *p)
{
	while (isspace((unsigned char)*p->cursor))
		p->cursor++;
	return *p->cursor;
}

static bool accept(struct parser *p, char c)
{
	if (!p->failed && peek(p) == c) {
		p->cursor++;
		return true;
	}
	return false;
}

static void expect(struct parser *p, char c)
{
	if (!accept(p, c))
		p->failed = true;
}

static size_t read_string(struct parser *p, char *out, size_t capacity)
{
	expect(p, '"');
	size_t length = 0;
	while (!p->failed && *p->cursor && *p->cursor != '"') {
		char c = *p->cursor++;
		if ((unsigned char)c < 32 || (out && length + 1 >= capacity)) {
			p->failed = true;
			break;
		}
		if (c == '\\' && *p->cursor)
			c = *p->cursor++;
		if (out)
			out[length] = c;
		length++;
	}
	if (out && length < capacity)
		out[length] = 0;
	expect(p, '"');
	return length;
}

static uint32_t read_uint(struct parser *p, uint32_t limit)
{
	uint32_t value = 0;
	if (!isdigit((unsigned char)peek(p)))
		p->failed = true;
	while (!p->failed && isdigit((unsigned char)*p->cursor)) {
		unsigned digit = (unsigned)(*p->cursor++ - '0');
		if (value > limit / 10u || (value == limit / 10u && digit > limit % 10u)) {
			p->failed = true;
			break;
		}
		value = value * 10u + digit;
	}
	return value;
}

static void read_cells(struct parser *p, struct state *state)
{
	state->count = 0;
	expect(p, '[');
	if (accept(p, ']'))
		return;
	do {
		if (state->count == MAX_CELLS) {
			p->failed = true;
			return;
		}
		expect(p, '[');
		uint32_t address = read_uint(p, 0xffffffu);
		expect(p, ',');
		uint8_t value = (uint8_t)read_uint(p, 255);
		expect(p, ']');
		state->cells[state->count++] = (struct cell){address, value};
	} while (accept(p, ','));
	expect(p, ']');
}

static void read_state(struct parser *p, struct state *state)
{
	unsigned seen = 0;
	expect(p, '{');
	do {
		char key[8] = "";
		read_string(p, key, sizeof key);
		expect(p, ':');
		unsigned field = 0;
		while (field < FIELD_COUNT && strcmp(key, fields[field]))
			field++;
		if (seen & (1u << field)) {
			p->failed = true;
			return;
		}
		seen |= 1u << field;
		if (field < FIELD_COUNT)
			state->reg[field] = read_uint(p, limits[field]);
		else if (!strcmp(key, "ram"))
			read_cells(p, state);
		else
			p->failed = true;
	} while (accept(p, ','));
	expect(p, '}');
	if (seen != (1u << (FIELD_COUNT + 1)) - 1)
		p->failed = true;
}

static void read_bus_value(struct parser *p, uint32_t limit)
{
	if (peek(p) == 'n' && !strncmp(p->cursor, "null", 4))
		p->cursor += 4;
	else
		(void)read_uint(p, limit);
}

static uint64_t read_cycles(struct parser *p)
{
	uint64_t cycles = 0;
	expect(p, '[');
	do {
		expect(p, '[');
		read_bus_value(p, 0xffffffu);
		expect(p, ',');
		read_bus_value(p, 255);
		expect(p, ',');
		read_string(p, NULL, 0);
		expect(p, ']');
		cycles++;
	} while (accept(p, ','));
	expect(p, ']');
	return cycles;
}

static bool read_fixture(const char *line, struct fixture *f)
{
	struct parser p = {.cursor = line};
	unsigned seen = 0;
	expect(&p, '{');
	do {
		char key[16] = "";
		read_string(&p, key, sizeof key);
		expect(&p, ':');
		unsigned field;
		if (!strcmp(key, "name")) {
			field = 1;
			read_string(&p, f->name, sizeof f->name);
		} else if (!strcmp(key, "initial")) {
			field = 2;
			read_state(&p, &f->initial);
		} else if (!strcmp(key, "final")) {
			field = 4;
			read_state(&p, &f->final);
		} else if (!strcmp(key, "cycles")) {
			field = 8;
			f->cycles = read_cycles(&p);
		} else {
			return false;
		}
		if (seen & field)
			return false;
		seen |= field;
	} while (accept(&p, ','));
	expect(&p, '}');
	return !p.failed && seen == 15 && peek(&p) == 0;
}

static void mark_dirty(struct test_memory *test, uint32_t address)
{
	uint32_t page = address >> 8;
	if (!test->dirty[page]) {
		test->dirty[page] = true;
		test->pages[test->count++] = (uint16_t)page;
	}
}

static void track_write(void *context, uint32_t address, uint8_t value)
{
	(void)value;
	mark_dirty(context, address);
}

static void clean_memory(struct test_memory *test)
{
	while (test->count) {
		unsigned page = test->pages[--test->count];
		memset(test->memory.ram + page * 256u, 0, 256);
		test->dirty[page] = false;
	}
}

static void compare(uint64_t actual, uint64_t expected, const char *field, uint32_t address,
	uint64_t *differences, char *first, const char *name)
{
	if (actual == expected)
		return;
	(*differences)++;
	if (*first)
		return;
	if (address > 0xffffffu)
		snprintf(first, 192, "%s %s expected %" PRIx64 ", got %" PRIx64,
			name, field, expected, actual);
	else
		snprintf(first, 192, "%s %s[$%06" PRIx32 "] expected %" PRIx64 ", got %" PRIx64,
			name, field, address, expected, actual);
}

static uint64_t test_case(struct test_memory *test, const struct fixture *f,
	unsigned opcode, char *first)
{
	const uint32_t *r = f->initial.reg;
	struct iigs_cpu cpu = {
		.pc = (uint16_t)r[PC], .s = (uint16_t)r[S], .p = (uint8_t)r[P], .a = (uint16_t)r[A],
		.x = (uint16_t)r[X], .y = (uint16_t)r[Y], .dbr = (uint8_t)r[DBR],
		.d = (uint16_t)r[DIRECT], .pbr = (uint8_t)r[PBR], .e = r[E] != 0, .memory = &test->memory,
	};
	for (size_t j = 0; j < f->initial.count; j++) {
		struct cell cell = f->initial.cells[j];
		test->memory.ram[cell.address] = cell.value;
		mark_dirty(test, cell.address);
	}
	uint64_t differences = 0;
	const uint32_t address = (uint32_t)cpu.pbr << 16 | cpu.pc;
	compare(test->memory.ram[address], opcode, "opcode", address, &differences, first, f->name);
	// The MVN/MVP traces contain a full series of seven-cycle byte transfers.
	uint64_t budget = opcode == 0x44 || opcode == 0x54 ? f->cycles : 1;
	enum iigs_stop stop = iigs_cpu_run(&cpu, budget);
	enum iigs_stop wanted = opcode == 0xcb ? IIGS_STOP_WAI : opcode == 0xdb ? IIGS_STOP_STP :
		IIGS_STOP_BUDGET;
	compare(stop, wanted, "stop", UINT32_MAX, &differences, first, f->name);
	const uint32_t actual[] = {cpu.pc, cpu.s, cpu.p, cpu.a, cpu.x, cpu.y, cpu.dbr, cpu.d, cpu.pbr, cpu.e};
	for (unsigned j = 0; j < FIELD_COUNT; j++)
		compare(actual[j], f->final.reg[j], fields[j], UINT32_MAX, &differences, first, f->name);
	compare(cpu.cycles, f->cycles, "cycles", UINT32_MAX, &differences, first, f->name);
	for (size_t j = 0; j < f->final.count; j++) {
		struct cell cell = f->final.cells[j];
		compare(test->memory.ram[cell.address], cell.value, "ram", cell.address,
			&differences, first, f->name);
	}
	clean_memory(test);
	return differences;
}

// The published files are a JSON array with an object per line. Returns the object without the punctuation of the array.
static char *one_object(char *line)
{
	size_t length = strlen(line);
	// A line without an end was cut: it is left as it is, and fails to parse.
	if (length + 1 == LINE_SIZE && line[length - 1] != '\n')
		return line;
	while (length && (isspace((unsigned char)line[length - 1]) || line[length - 1] == ',' || line[length - 1] == ']'))
		line[--length] = 0;
	while (isspace((unsigned char)*line) || *line == '[')
		line++;
	return line;
}

static struct counts read_file(const char *path, const char *name, struct test_memory *test,
	struct fixture *fixture, char *line, unsigned opcode)
{
	struct counts result = {0};
	char first[192] = "";
	gzFile input = gzopen(path, "rb");
	if (!input) {
		printf("%s: cannot open file\n", name);
		result.errors++;
		return result;
	}
	while (gzgets(input, line, LINE_SIZE)) {
		char *test_text = one_object(line);
		if (!*test_text)
			continue;
		result.cases++;
		if (!read_fixture(test_text, fixture)) {
			result.errors++;
			if (!*first)
				snprintf(first, sizeof first, "invalid test at line %" PRIu64, result.cases);
			// A line too long to fit leaves its suffix in the file.
			if (strlen(line) + 1 == LINE_SIZE)
				break;
			continue;
		}
		uint64_t differences = test_case(test, fixture, opcode, first);
		result.differences += differences;
		result.failed += differences != 0;
	}
	bool eof = gzeof(input) != 0;
	if (gzclose(input) != Z_OK || !eof || !result.cases) {
		result.errors++;
		if (!*first)
			snprintf(first, sizeof first, "incomplete file");
	}
	if (*first)
		printf("%s: %" PRIu64 " failing cases, %" PRIu64 " differences, %" PRIu64
			" input errors, first %s\n", name, result.failed, result.differences, result.errors, first);
	return result;
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "Usage: %s vector-directory\n", argv[0]);
		return EXIT_FAILURE;
	}
	struct stat info;
	if (!*argv[1] || (stat(argv[1], &info) == -1 && errno == ENOENT)) {
		printf("skipped: IIGS_TESTS65816_DIR does not name the folder v1 of https://github.com/SingleStepTests/65816\n");
		return 77;
	}
	struct test_memory *test = calloc(1, sizeof *test);
	struct fixture *fixture = malloc(sizeof *fixture);
	char *line = malloc(LINE_SIZE);
	size_t path_size = strlen(argv[1]) + 32;
	char *path = malloc(path_size);
	if (!test || !fixture || !line || !path || !iigs_memory_init(&test->memory)) {
		fprintf(stderr, "Cannot allocate vector runner state\n");
		free(path);
		free(line);
		free(fixture);
		free(test);
		return EXIT_FAILURE;
	}
	memset(test->memory.page, IIGS_PAGE_SHADOW, sizeof test->memory.page);
	test->memory.context = test;
	test->memory.shadow_write = track_write;

	struct counts total = {0};
	unsigned passed_files = 0;
	for (unsigned opcode = 0; opcode < 256; opcode++) {
		for (unsigned mode = 0; mode < 2; mode++) {
			char name[16];
			snprintf(name, sizeof name, "%02x.%c.json", opcode, mode ? 'n' : 'e');
			snprintf(path, path_size, "%s/%s", argv[1], name);
			// or a selection of the tests, an object per line, packed
			if (stat(path, &info) == -1) {
				snprintf(name, sizeof name, "%02x.%c.jsonl.gz", opcode, mode ? 'n' : 'e');
				snprintf(path, path_size, "%s/%s", argv[1], name);
			}
			struct counts result = read_file(path, name, test, fixture, line, opcode);
			total.cases += result.cases;
			total.differences += result.differences;
			total.failed += result.failed;
			total.errors += result.errors;
			passed_files += !result.failed && !result.errors;
		}
	}
	printf("%u/512 files passed, %" PRIu64 " cases, %" PRIu64 " failing cases, %" PRIu64
		" differences, %" PRIu64 " input errors\n",
		passed_files, total.cases, total.failed, total.differences, total.errors);

	iigs_memory_free(&test->memory);
	free(path);
	free(line);
	free(fixture);
	free(test);
	return passed_files == 512 ? EXIT_SUCCESS : EXIT_FAILURE;
}
