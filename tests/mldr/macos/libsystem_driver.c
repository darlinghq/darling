/* SPDX-License-Identifier: GPL-3.0-only */
/* Launcher driver: launcher EXE LIBSYSTEM_PATH [guest args...]. Maps each dependency of EXE through
 * the install-name table below, links, then calls EXE's entry as main(). No host libc calls. */
#include <stddef.h>
#include "binder.h"
#include "sys_host.h"

#ifndef LIBSYSTEM_INSTALL_NAME
#define LIBSYSTEM_INSTALL_NAME "/usr/lib/libSystem.B.dylib"
#endif

#define DRIVER_MAX_LIBS 8 /* an image is 256 KB; the guests of this driver name one */
static struct macho_image exe, libs[DRIVER_MAX_LIBS];
static const struct macho_image *lib_ptrs[DRIVER_MAX_LIBS];

static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static void say_hex(const char *label, uint64_t v)
{
	char b[19] = "0x................"; /* fixed width keeps the output trivially parseable */
	for (int i = 0; i < 16; i++) b[2 + i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 15];
	b[18] = 0;
	macho_say(label); macho_say(b);
}

static void say_span(const char *what, const struct macho_image *img)
{
	uint64_t lo = ~0ull, hi = 0;
	for (int i = 0; i < img->nsegs; i++) {
		if (!img->segs[i].mapped) continue;
		if (img->segs[i].vmaddr < lo) lo = img->segs[i].vmaddr;
		if (img->segs[i].vmaddr + img->segs[i].vmsize > hi) hi = img->segs[i].vmaddr + img->segs[i].vmsize;
	}
	macho_say("launcher: span "); macho_say(what); say_hex(" ", lo); say_hex(" ", hi); macho_say("\n");
}

/* install name -> file; one entry for now */
static const char *resolve(const char *install_name, const char *libsystem_path)
{
	if (streq(install_name, LIBSYSTEM_INSTALL_NAME)) return libsystem_path;
	return 0;
}

static long driver_main(long argc, char **argv)
{
	if (argc < 3) macho_die("usage: launcher EXE LIBSYSTEM_PATH [guest args...]");
	macho_map_image(argv[1], &exe);
	if (exe.ndeps > DRIVER_MAX_LIBS) macho_die("more dependencies than this driver takes");
	for (int i = 0; i < exe.ndeps; i++) {
		for (int j = 0; j < i; j++)
			if (streq(exe.deps[i], exe.deps[j])) { macho_say("launcher: duplicate dependency "); macho_say(exe.deps[i]); macho_say("\n"); sys_exit(1); }
		const char *path = resolve(exe.deps[i], argv[2]);
		if (!path) { macho_say("launcher: no mapping for dependency "); macho_say(exe.deps[i]); macho_say("\n"); sys_exit(1); }
		macho_map_image(path, &libs[i]);
		lib_ptrs[i] = &libs[i];
		binder_link(&libs[i], 0, 0);
	}
	binder_link(&exe, lib_ptrs, exe.ndeps);
	say_span("exe", &exe);
	if (exe.ndeps) say_span("libsystem", &libs[0]);
	if (!exe.entry) macho_die("no entry point");
	long (*entry)(long, char **) = (long (*)(long, char **))exe.entry;
	argv[2] = argv[1]; /* guest argv[0] is the executable, guest args follow */
	entry(argc - 2, argv + 2);
	macho_die("guest returned");
	return 1;
}

long start(long argc, char **argv) { return driver_main(argc, argv); }
