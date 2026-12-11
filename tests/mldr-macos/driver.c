/* SPDX-License-Identifier: GPL-3.0-only */
/* Test driver for macho_map: maps images and calls them. Usage:
 *   launcher A B [sleep-seconds]    map B then A, call A(B)
 *   launcher T --tail ADDR LEN [ro]  map T, call T(ADDR, LEN, ro): T reads LEN bytes at ADDR, with ro it also
 *                           checks that the page is not writable
 * Like macho_map.c it makes no host libc calls. */
#include <stddef.h>
#include "macho_map.h"
#include "sys_host.h"

typedef void (*b_fn)(const char *, long);

static uint64_t parse(const char *s) /* decimal or 0x hex */
{
	uint64_t v = 0; int base = 10;
	if (s[0] == '0' && s[1] == 'x') { base = 16; s += 2; }
	for (; *s; s++) {
		int d = *s >= 'a' ? *s - 'a' + 10 : *s - '0';
		if (d < 0 || d >= base) macho_die("bad number");
		v = v * base + d;
	}
	return v;
}

static long driver_main(long argc, char **argv)
{
	if ((argc == 5 || argc == 6) && argv[2][0] == '-' && argv[2][1] == '-' && argv[2][2] == 't') {
		void (*t)(uint64_t, long, long) = (void (*)(uint64_t, long, long))macho_map_file(argv[1]);
		t(parse(argv[3]), (long)parse(argv[4]), argc == 6);
		sys_exit(0);
	}
	if (argc < 3) macho_die("usage: launcher A B [sleep-seconds] | launcher T --tail ADDR LEN");
	b_fn b = (b_fn)macho_map_file(argv[2]);
	void (*a)(b_fn) = (void (*)(b_fn))macho_map_file(argv[1]);
	a(b);
	macho_say("launcher: done\n");
	if (argc > 3) sys_sleep((long)parse(argv[3])); /* pause so lldb can inspect us */
	sys_exit(0);
	return 0;
}

#if defined(__aarch64__)
/* Entry point (-e _start): dyld calls it like main(). */
long start(long argc, char **argv) { return driver_main(argc, argv); }
#else
long start_c(long *sp) { return driver_main(sp[0], (char **)(sp + 1)); }
__asm__(".globl _start\n_start:\n  mov %rsp, %rdi\n  and $-16, %rsp\n  call _start_c\n  ud2\n");
#endif
