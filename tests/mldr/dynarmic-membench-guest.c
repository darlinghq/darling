/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// A benchmark of memory-bound guest code: summing and filling an array, copying bytes and measuring strings, and a
// small bytecode interpreter whose program, stack and variables are in memory. Prints the time of each part in
// milliseconds and a checksum (which must not change between runs).

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { WORDS = 1 << 21, BYTES = 1 << 20 };

static double now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

static uint64_t sum_words(const volatile uint64_t* words, size_t count, int passes)
{
	uint64_t sum = 0;
	for (int pass = 0; pass < passes; ++pass) {
		for (size_t i = 0; i < count; ++i)
			sum += words[i];
	}
	return sum;
}

static void fill_words(volatile uint64_t* words, size_t count, int passes)
{
	for (int pass = 0; pass < passes; ++pass) {
		for (size_t i = 0; i < count; ++i)
			words[i] = i * pass;
	}
}

static uint64_t copy_bytes(volatile char* to, const volatile char* from, size_t count, int passes)
{
	uint64_t total = 0;
	for (int pass = 0; pass < passes; ++pass) {
		for (size_t i = 0; i < count; ++i)
			to[i] = from[i];
		size_t length = 0;
		while (to[length])
			++length;
		total += length;
	}
	return total;
}

enum op { PUSH, LOAD, STORE, ADD, MUL, SUB, MOD, JNZ, DUP, HALT };

// var0 = n; var1 = 0; do { var1 = (var1 + var0 * var0) % 1000003; var0 -= 1 } while (var0)
static const int32_t program[] = {
	PUSH, 0, STORE, 1,
	/* 4 */ LOAD, 1, LOAD, 0, LOAD, 0, MUL, ADD, PUSH, 1000003, MOD, STORE, 1,
	LOAD, 0, PUSH, 1, SUB, DUP, STORE, 0, JNZ, 4,
	HALT,
};

static int64_t interpret(const volatile int32_t* code, int64_t n)
{
	volatile int64_t stack[64];
	volatile int64_t vars[4] = {n};
	int sp = 0;
	for (int pc = 0;;) {
		switch (code[pc++]) {
		case PUSH: stack[sp++] = code[pc++]; break;
		case LOAD: stack[sp++] = vars[code[pc++]]; break;
		case STORE: vars[code[pc++]] = stack[--sp]; break;
		case ADD: sp--; stack[sp - 1] = stack[sp - 1] + stack[sp]; break;
		case MUL: sp--; stack[sp - 1] = stack[sp - 1] * stack[sp]; break;
		case SUB: sp--; stack[sp - 1] = stack[sp - 1] - stack[sp]; break;
		case MOD: sp--; stack[sp - 1] = stack[sp - 1] % stack[sp]; break;
		case DUP: stack[sp] = stack[sp - 1]; sp++; break;
		case JNZ: { const int target = code[pc++]; if (stack[--sp]) pc = target; break; }
		case HALT: return vars[1];
		}
	}
}

int main(int argc, char** argv)
{
	const int scale = argc > 1 ? atoi(argv[1]) : 1;
	uint64_t* words = malloc(WORDS * sizeof(*words));
	char* from = malloc(BYTES + 1);
	char* to = malloc(BYTES + 1);
	if (!words || !from || !to)
		return 1;
	memset(from, 'x', BYTES);
	from[BYTES] = 0;
	to[BYTES] = 0;

	double t = now_ms();
	fill_words(words, WORDS, 4 * scale);
	const double fill = now_ms() - t;
	t = now_ms();
	const uint64_t sum = sum_words(words, WORDS, 4 * scale);
	const double load = now_ms() - t;
	t = now_ms();
	const uint64_t copied = copy_bytes(to, from, BYTES, 4 * scale);
	const double copy = now_ms() - t;
	t = now_ms();
	const int64_t result = interpret(program, 2000000LL * scale);
	const double interp = now_ms() - t;

	printf("fill %.0f ms\nload %.0f ms\ncopy+strlen %.0f ms\ninterpreter %.0f ms\ntotal %.0f ms\n",
		fill, load, copy, interp, fill + load + copy + interp);
	printf("checksum %llx %llx %lld\n", (unsigned long long)sum, (unsigned long long)copied, (long long)result);
	return 0;
}
