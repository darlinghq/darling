/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint64_t mixed_args(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h,
	int8_t i, double f1, double f2, double f3, double f4, double f5, double f6, double f7, double f8,
	int16_t j, float f9, uint64_t k)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h +
		(uint64_t)(100 * (f1 + 2 * f2 + 3 * f3 + 4 * f4 + 5 * f5 + 6 * f6 + 7 * f7 + 8 * f8 + 9 * f9)) +
		(uint64_t)(-32 * i - j) + k;
}

const char* greeting(int present)
{
	return present ? "Darwin ARM64 guest" : 0;
}

// aggregates passed and returned by value
struct pair { int64_t a, b; };
struct vec3 { double x, y, z; };
struct big { int64_t v[5]; };
struct mixed { int32_t i; float f; };

int64_t pair_value(struct pair p)
{
	return p.a * 10 + p.b;
}

struct pair pair_make(int64_t a, int64_t b)
{
	return (struct pair){ a, b };
}

struct vec3 vec3_scale(struct vec3 v, double k)
{
	return (struct vec3){ v.x * k, v.y * k, v.z * k };
}

int64_t big_sum(struct big b, int64_t extra)
{
	return b.v[0] + b.v[1] + b.v[2] + b.v[3] + b.v[4] + extra;
}

struct big big_make(int64_t first)
{
	return (struct big){ { first, first + 1, first + 2, first + 3, first + 4 } };
}

double mixed_value(struct mixed m)
{
	return m.i + m.f;
}

// callbacks
int64_t apply(int64_t (*fn)(int64_t, double), int64_t v)
{
	return fn(v, 0.5) + 1;
}

static int64_t seven(void)
{
	return 7;
}

int64_t hand_over(int64_t (*fn)(void* user, int64_t (*get)(void)), void* user)
{
	return fn(user, seven);
}

struct ops { int64_t (*op)(int64_t); int64_t bias; };

int64_t use_ops(const struct ops* ops, int64_t v)
{
	return ops->op(v) + ops->bias;
}

// a struct whose second field is narrower on the guest's side
struct span { int64_t start; int64_t length; };

int64_t span_end(const struct span* s)
{
	return s->start + s->length;
}

void span_grow(struct span* s, int64_t by)
{
	s->length += by;
}

// variadic arguments
int64_t sum_list(int64_t first, ...)
{
	va_list ap;
	int64_t total = first;
	va_start(ap, first);
	for (int64_t v; (v = va_arg(ap, int64_t)) != 0;)
		total += v;
	va_end(ap);
	return total;
}

int format_text(char* out, size_t size, const char* format, ...)
{
	va_list ap;
	va_start(ap, format);
	const int n = vsnprintf(out, size, format, ap);
	va_end(ap);
	return n;
}

// data
const int64_t answer = 42;
char scratch[64] = "host data";

// which variadic arguments there are is said by another argument, as libtiff's tag does: 'i' an int, 'p' a
// pointer-sized one, 'd' a double
double sum_kinds(const char* kinds, ...)
{
	va_list ap;
	double total = 0;
	va_start(ap, kinds);
	for (; *kinds; ++kinds) {
		if (*kinds == 'd')
			total += va_arg(ap, double);
		else if (*kinds == 'i')
			total += va_arg(ap, int);
		else
			total += va_arg(ap, int64_t);
	}
	va_end(ap);
	return total;
}

void print_value(FILE* file, int64_t value)
{
	fprintf(file, "value %lld\n", (long long)value);
}
