/* SPDX-License-Identifier: GPL-3.0-only */
/* PackBits and UnpackBits of a program whose heap is a zone (classic_qd_carbon.c, bits24): the two parameters are the program's own pointer variables,
   whose values are guest addresses, with the flag bytes of a master pointer in the top byte with 24-bit addressing. Darling's routine gets host pointers
   and the variables get the advanced guest addresses back, flags kept. The mocks of Darling's PackBits and UnpackBits copy count bytes and advance both
   pointers. Each case runs in a process of its own, in a window (macOS) or at base 0, and with 24-bit addressing. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_mem.h"
#include "classic_qd_carbon.h"
#include "classic_test.h"
#include "toolbox_mocks.h"

static void copy_bytes(void **src, void **dst, int16_t n)
{
	memcpy(*dst, *src, (size_t)n);
	*src = (uint8_t *)*src + n;
	*dst = (uint8_t *)*dst + n;
}
static void mock_PackBits(void **src, void **dst, int16_t n) { copy_bytes(src, dst, n); }
static void mock_UnpackBits(void **src, void **dst, int16_t n) { copy_bytes(src, dst, n); }

void (*classic_glue_import(const char *name))(void)
{
	void (*f)(void) = tb_import(name);

	if (f == NULL && !strcmp(name, "PackBits"))
		f = (void (*)(void))mock_PackBits;
	else if (f == NULL && !strcmp(name, "UnpackBits"))
		f = (void (*)(void))mock_UnpackBits;
	if (f == NULL)
		fprintf(stderr, "check_qd_bits: the import %s is not mocked\n", name);
	return f != NULL ? f : (void (*)(void))abort;
}
void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

/* the program's variables hold the addresses of its blocks (with the flag byte 0x80 of a locked handle with 24-bit addressing) */
static int run_case(void (*call)(void *, void *, int16_t))
{
	const uint32_t flags = tb.addr24 ? 0x80000000u : 0;
	uint8_t *src = tb_scratch(16), *dst = tb_scratch(16), *sv = tb_scratch(4), *dv = tb_scratch(4);
	int i;

	for (i = 0; i < 8; i++)
		src[i] = (uint8_t)(0x30 + i);
	classic_put32(sv, flags | tb_guest(src));
	classic_put32(dv, flags | tb_guest(dst));
	call(sv, dv, 8);
	return !(memcmp(dst, src, 8) == 0 && classic_get32(sv) == (flags | (tb_guest(src) + 8)) && classic_get32(dv) == (flags | (tb_guest(dst) + 8)));
}
static int case_pack(void) { return run_case(classic24_PackBits); }
static int case_unpack(void) { return run_case(classic24_UnpackBits); }

static const struct { const char *name; int (*run)(void); } cases[] = {
	{ "PackBits: the pointer variables hold guest addresses, the routine gets host pointers", case_pack },
	{ "UnpackBits: the pointer variables hold guest addresses, the routine gets host pointers", case_unpack },
};

int main(void)
{
	size_t i;
	int mode;

	for (mode = 0; mode < 2; mode++)
		for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
			pid_t pid;
			int status = 0, r;
			char label[160];

			fflush(stdout);
			if ((pid = fork()) == 0) {
				tb.addr24 = mode;
				if ((r = tb_open()) != 0)
					_exit(r);
				r = cases[i].run();
				fflush(stdout);
				_exit(r);
			}
			waitpid(pid, &status, 0);
			snprintf(label, sizeof label, "%s (%s addressing)", cases[i].name, mode ? "24-bit" : "32-bit");
			CHECK(label, WIFEXITED(status) && WEXITSTATUS(status) == 0);
		}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
