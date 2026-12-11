/* SPDX-License-Identifier: GPL-3.0-only */
/* Test driver for the binder. Usage: launcher EXE DYLIB
 * Maps DYLIB and EXE, links both, checks that segments flagged read-only really are, then calls
 * EXE's entry point. Like binder.c it makes no host libc calls. */
#include <stddef.h>
#include "binder.h"
#include "sys_host.h"

static struct macho_image lib, exe;

static long driver_main(long argc, char **argv)
{
	if (argc != 3) macho_die("usage: launcher EXE DYLIB");
	macho_map_image(argv[2], &lib);
	macho_map_image(argv[1], &exe);
	const struct macho_image *libs[1] = { &lib };
	binder_link(&lib, 0, 0);
	binder_link(&exe, libs, 1);
	long fd = sys_open("/dev/zero", 0), nro = 0;
	for (int i = 0; i < exe.nsegs; i++) {
		if (!exe.segs[i].mapped || !(exe.segs[i].flags & SG_READ_ONLY)) continue;
		/* a kernel write into a read-only page fails with EFAULT */
		if (fd < 0 || sys_read(fd, (void *)exe.segs[i].vmaddr, 1) != -14) macho_die("read-only segment is writable");
		nro++;
	}
	if (!nro) macho_die("no read-only segment to check");
	macho_say("read-only segments ok\n");
	((void (*)(void))exe.entry)();
	macho_die("guest returned");
	return 1;
}

long start(long argc, char **argv) { return driver_main(argc, argv); }
