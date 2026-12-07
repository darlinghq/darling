/* SPDX-License-Identifier: GPL-3.0-only */
/* The StdCLib runtime names of cfm_stdclib.c on a fake host that maps from the heap: which names, what is mapped
   and protected, the addresses and the bytes written. What the code does when it runs is checked on the PowerPC
   interpreter (run_fixture.c, scenario setjmp). `check_stdclib --dump` prints the words of the code page for
   check_stdclib_asm.sh. */
#include <stdlib.h>

#include "cfm_stdclib.h"
#include "cfm_test.h"

#define MAP_BASE 0x40000000u

struct fake {
	int fail_map_at, fail_protect;  /* the number of the map call (1-based) that fails, 0 for none */
	unsigned maps, protects;
	uint8_t *region[4];
	uint32_t length[4], address[4];
	uint8_t *protected_host;
	uint32_t protected_length;
	unsigned protected_prot;
};

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->maps++;

	if (f->fail_map_at == (int)n + 1 || n >= 4)
		return 0;
	f->region[n] = calloc(1, length);
	f->length[n] = length;
	f->address[n] = MAP_BASE + 0x100000u * n;
	*host = f->region[n];
	*address = f->address[n];
	return f->region[n] != NULL;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;

	f->protects++;
	f->protected_host = host; f->protected_length = length; f->protected_prot = prot;
	return !f->fail_protect;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void test_names(void)
{
	CHECK("__setjmp and longjmp are code", cfm_stdclib_kind("__setjmp") == CFM_STDCLIB_CODE
		&& cfm_stdclib_kind("longjmp") == CFM_STDCLIB_CODE);
	CHECK("__C_phase and __target_for_exit are data", cfm_stdclib_kind("__C_phase") == CFM_STDCLIB_DATA
		&& cfm_stdclib_kind("__target_for_exit") == CFM_STDCLIB_DATA);
	CHECK("the other setjmp family names are libSystem's, whose jmp_buf is not ours", cfm_stdclib_kind("setjmp")
		== CFM_STDCLIB_NONE && cfm_stdclib_kind("_setjmp") == CFM_STDCLIB_NONE
		&& cfm_stdclib_kind("_longjmp") == CFM_STDCLIB_NONE && cfm_stdclib_kind("siglongjmp") == CFM_STDCLIB_NONE);
	CHECK("exact match only", cfm_stdclib_kind("Longjmp") == CFM_STDCLIB_NONE && cfm_stdclib_kind("__setjmp ")
		== CFM_STDCLIB_NONE && cfm_stdclib_kind("__C_phas") == CFM_STDCLIB_NONE && cfm_stdclib_kind("") == CFM_STDCLIB_NONE);
}

static void rig(struct fake *f, struct cfm_host *h)
{
	memset(f, 0, sizeof *f);
	memset(h, 0, sizeof *h);
	h->ctx = f;
	h->map = fake_map;
	h->protect = fake_protect;
}

static void test_install(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_stdclib s;
	uint32_t i;
	int zero = 1;

	rig(&f, &h);
	memset(&s, 0, sizeof s);
	CHECK("install succeeds", cfm_stdclib_install(&h, &s) == 1 && s.installed);
	CHECK("the code page and the data region were mapped, once", f.maps == 2 && f.length[0] == 4096
		&& f.length[1] == 4096 + 4 * 4096);
	CHECK("only the code page is protected, read and execute", f.protects == 1 && f.protected_host == f.region[0]
		&& f.protected_length == 4096 && f.protected_prot == (CFM_PROT_READ | CFM_PROT_EXEC));
	CHECK("__setjmp is the start of the code and longjmp is in the same page", s.setjmp_code == f.address[0]
		&& s.longjmp_code > s.setjmp_code && s.longjmp_code < s.setjmp_code + 4096 && s.longjmp_code % 4 == 0);
	CHECK("__C_phase is the start of the data region, __target_for_exit follows it", s.c_phase == f.address[1]
		&& s.target_for_exit == s.c_phase + 256);
	CHECK("the addresses by name", cfm_stdclib_address(&s, "__setjmp") == s.setjmp_code
		&& cfm_stdclib_address(&s, "longjmp") == s.longjmp_code && cfm_stdclib_address(&s, "__C_phase") == s.c_phase
		&& cfm_stdclib_address(&s, "__target_for_exit") == s.target_for_exit
		&& cfm_stdclib_address(&s, "setjmp") == 0);
	for (i = 0; i < f.length[1]; i++)
		zero &= f.region[1][i] == 0;
	CHECK("the data starts as zeros", zero);
	CHECK("the code is the words of cfm_setjmp.s but for the table address, which is the data region's second page",
		be32(f.region[0]) == cfm_stdclib_code[0] && be32(f.region[0] + 4 * 54) == cfm_stdclib_code[54]
		&& be32(f.region[0] + 4 * 95) == f.address[1] + 4096 && be32(f.region[0] + 4 * 94) == cfm_stdclib_code[94]);
	CHECK("the code is 96 words, the rest of the page is zero", cfm_stdclib_code_words == 96
		&& be32(f.region[0] + 4 * 96) == 0 && be32(f.region[0] + 4092) == 0);
}

static void test_failures(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_stdclib s;

	rig(&f, &h); f.fail_map_at = 1; memset(&s, 0, sizeof s);
	CHECK("no memory for the code page", cfm_stdclib_install(&h, &s) == 0 && !s.installed && f.protects == 0);
	rig(&f, &h); f.fail_map_at = 2; memset(&s, 0, sizeof s);
	CHECK("no memory for the data region", cfm_stdclib_install(&h, &s) == 0 && !s.installed && f.protects == 0);
	rig(&f, &h); f.fail_protect = 1; memset(&s, 0, sizeof s);
	CHECK("a code page that cannot be protected", cfm_stdclib_install(&h, &s) == 0 && !s.installed && f.protects == 1);
}

int main(int argc, char **argv)
{
	unsigned i;

	if (argc == 2 && strcmp(argv[1], "--constants") == 0) {
		printf("SLOTS=%d SLOT=%d\n", CFM_STDCLIB_SLOTS, CFM_STDCLIB_SLOT);
		return 0;
	}
	if (argc == 2 && strcmp(argv[1], "--dump") == 0) {
		for (i = 0; i < cfm_stdclib_code_words; i++)
			printf("%08x\n", cfm_stdclib_code[i]);
		return 0;
	}
	test_names();
	test_install();
	test_failures();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
