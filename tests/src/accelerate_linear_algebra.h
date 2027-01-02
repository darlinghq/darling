/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * License: GPL-3.0-or-later
 */

/* Shared by the tests of Accelerate's BLAS and LAPACK: numbers of all four types, matrices of them, and a way to run
   the same checks with each kernel set of our libBLAS. */

#include <complex.h>
#include <float.h>
#include <mach-o/dyld.h>
#include <mach-o/nlist.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef double _Complex Number;

static int failures;
static const char *kernels = "default";

#define CHECK(condition, ...) \
	do { \
		if (!(condition)) { \
			if (failures++ < 40) { \
				printf("FAIL (%s kernels), line %d: ", kernels, __LINE__); \
				printf(__VA_ARGS__); \
				printf("\n"); \
			} \
		} \
	} while (0)

static const char types[] = "sdcz";

static int is_complex(char type) { return type == 'c' || type == 'z'; }
static int is_double(char type) { return type == 'd' || type == 'z'; }
static size_t size_of(char type) { return (is_double(type) ? 8 : 4) * (is_complex(type) ? 2 : 1); }
static double epsilon(char type) { return is_double(type) ? DBL_EPSILON : FLT_EPSILON; }

static Number get(char type, const void *data, ptrdiff_t i)
{
	switch (type) {
	case 's': return ((const float *) data)[i];
	case 'd': return ((const double *) data)[i];
	case 'c': return ((const float *) data)[2 * i] + I * ((const float *) data)[2 * i + 1];
	default: return ((const double *) data)[2 * i] + I * ((const double *) data)[2 * i + 1];
	}
}

static void put(char type, void *data, ptrdiff_t i, Number value)
{
	switch (type) {
	case 's': ((float *) data)[i] = creal(value); break;
	case 'd': ((double *) data)[i] = creal(value); break;
	case 'c': ((float *) data)[2 * i] = creal(value); ((float *) data)[2 * i + 1] = cimag(value); break;
	default: ((double *) data)[2 * i] = creal(value); ((double *) data)[2 * i + 1] = cimag(value); break;
	}
}

static uint32_t random_state = 1;

static double random_real(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return (int) (random_state % 2001) / 1000.0 - 1;
}

static void *random_numbers(char type, size_t count)
{
	char *data = malloc((count + 1) * size_of(type));
	for (size_t i = 0; i < count; i++) {
		const double real = random_real(), imaginary = random_real();
		put(type, data, i, real + I * imaginary);
	}
	return data;
}

static void *copy_of(char type, const void *data, size_t count)
{
	void *copy = malloc((count + 1) * size_of(type));
	memcpy(copy, data, count * size_of(type));
	return copy;
}

/*
 * Runs the checks once for each kernel set of Darling's libBLAS that this CPU can run. The function that selects one
 * is not exported; it is found in the symbol table. Elsewhere the checks run once.
 */
static int (*find_kernel_selector(void))(const char *)
{
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *name = _dyld_get_image_name(i);
		const size_t length = strlen(name);
		if (length < 14 || strcmp(name + length - 14, "/libBLAS.dylib"))
			continue;

#ifdef __LP64__
		typedef struct mach_header_64 Header;
		typedef struct segment_command_64 Segment;
		typedef struct nlist_64 Symbol;
		const uint32_t segment_command = LC_SEGMENT_64;
#else
		typedef struct mach_header Header;
		typedef struct segment_command Segment;
		typedef struct nlist Symbol;
		const uint32_t segment_command = LC_SEGMENT;
#endif
		const Header *header = (const Header *) _dyld_get_image_header(i);
		const intptr_t slide = _dyld_get_image_vmaddr_slide(i);
		const struct load_command *command = (const struct load_command *) (header + 1);
		const Segment *linkedit = NULL;
		const struct symtab_command *table = NULL;
		for (uint32_t c = 0; c < header->ncmds; c++) {
			if (command->cmd == segment_command && !strcmp(((const Segment *) command)->segname, "__LINKEDIT"))
				linkedit = (const Segment *) command;
			else if (command->cmd == LC_SYMTAB)
				table = (const struct symtab_command *) command;
			command = (const struct load_command *) ((const char *) command + command->cmdsize);
		}
		if (!linkedit || !table)
			continue;
		const char *base = (const char *) (linkedit->vmaddr + slide - linkedit->fileoff);
		const Symbol *symbols = (const Symbol *) (base + table->symoff);
		for (uint32_t s = 0; s < table->nsyms; s++) {
			if (!strcmp(base + table->stroff + symbols[s].n_un.n_strx, "_openblas_darling_select_cpu"))
				return (int (*)(const char *)) (symbols[s].n_value + slide);
		}
	}
	return NULL;
}

__attribute__((unused))
static void with_each_kernel(void (*checks)(void))
{
	static const char *const names[] = {
		"CORE2", "SANDYBRIDGE", "HASWELL", "ZEN", "SKYLAKEX", "PRESCOTT", "NEHALEM", "ARMV8", "GENERIC"
	};
	int (*select)(const char *) = find_kernel_selector();

	checks();
	for (size_t i = 0; select && i < sizeof(names) / sizeof(names[0]); i++) {
		if (select(names[i]))
			continue;
		kernels = names[i];
		const int before = failures;
		checks();
		printf("%s: %s\n", names[i], failures == before ? "OK" : "failed");
	}
}
