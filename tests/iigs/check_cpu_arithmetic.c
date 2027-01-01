// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// Runs cpu_arithmetic.s, a guest program that multiplies, divides and makes a CRC-32, and compares its results with C.
#include "iigs_machine.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

// The CRC-32 of ISO 3309, bit by bit
static uint32_t crc32(const uint8_t *bytes, size_t size)
{
	uint32_t crc = 0xffffffffu;
	for (size_t j = 0; j < size; j++) {
		crc ^= bytes[j];
		for (unsigned bit = 0; bit < 8; bit++)
			crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
	}
	return ~crc;
}

static uint32_t get_long(const uint8_t *ram, unsigned address)
{
	uint32_t value = 0;
	for (unsigned j = 0; j < 4; j++)
		value |= (uint32_t)ram[address + j] << (8 * j);
	return value;
}

static void put_long(uint8_t *ram, unsigned address, uint32_t value)
{
	for (unsigned j = 0; j < 4; j++)
		ram[address + j] = (uint8_t)(value >> (8 * j));
}

static bool check(const char *name, uint64_t actual, uint64_t expected)
{
	if (actual != expected)
		fprintf(stderr, "%s expected %08" PRIx64 ", got %08" PRIx64 "\n", name, expected, actual);
	return actual == expected;
}

int main(int argc, char **argv)
{
	if (argc != 2)
		return EXIT_FAILURE;
	FILE *program = fopen(argv[1], "rb");
	if (!program)
		return EXIT_FAILURE;
	struct iigs_memory memory;
	if (!iigs_memory_init(&memory)) {
		fclose(program);
		return EXIT_FAILURE;
	}
	size_t size = fread(memory.ram + 0x8000, 1, 0x4000, program);
	bool ok = size != 0 && fgetc(program) == EOF && !ferror(program);
	fclose(program);

	static const uint32_t operands[][2] = {
		{0, 1}, {0xf8310257u, 0x1234u}, {0xffffffffu, 0x80000801u},
		{0xffffffffu, 1}, {0x12345678u, 0x87654321u}, {0x81fffe00u, 0x81fffe00u},
	};
	uint32_t random = 0x713625a3u;
	for (size_t j = 0; ok && j < sizeof operands / sizeof operands[0]; j++) {
		uint32_t left = operands[j][0];
		uint32_t right = operands[j][1];
		uint32_t expected_crc;
		put_long(memory.ram, 0, left);
		put_long(memory.ram, 4, right);
		for (unsigned k = 0; k < 4096; k++) {
			random = random * 1664525u + 1013904223u;
			memory.ram[0x2000 + k] = (uint8_t)(random >> 24);
		}
		expected_crc = crc32(memory.ram + 0x2000, 4096);

		memory.ram[0xfffd] = 0x80;
		struct iigs_cpu cpu;
		iigs_cpu_reset(&cpu, &memory);
		enum iigs_stop stop = iigs_cpu_run(&cpu, 2000000);
		uint64_t product = get_long(memory.ram, 8) | (uint64_t)get_long(memory.ram, 12) << 32;
		ok = check("stop reason", stop, IIGS_STOP_STP);
		ok = check("product", product, (uint64_t)left * right) && ok;
		ok = check("quotient", get_long(memory.ram, 16), left / right) && ok;
		ok = check("remainder", get_long(memory.ram, 20), left % right) && ok;
		ok = check("CRC-32", get_long(memory.ram, 36), expected_crc) && ok;
	}

	iigs_memory_free(&memory);
	return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
