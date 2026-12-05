#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Starts an i386 Mach-O executable the way mldr does on an aarch64 host, minus the darlingserver connection: the real
// 32-bit loader (loader.c) maps the image into guest memory, emu_space32_setup() places the commpage and the main
// stack, the real setup_stack32() (stack.c) builds the Mach-O entry stack, and emu_start_main_thread32() runs it
// through the shim. mldr.c itself is not compiled here: its setup_space() calls emu_space32_setup() and nothing else
// of the i386 path, and the definitions below stand in for the rest of what loader.c and stack.c take from it.
//
//   DARLING_EMU_BACKEND=libdarling-fexcore.so emu_i386_macho_run MACHO [ARG...]
//
// The guest sees MACHO as argv[0], the ARGs, and the environment HELLO=world, FOO=bar. Build and run:
// tests/mldr/build-emu-i386-run.sh and run-emu-guest-tests.sh (a 4 KiB-page kernel: FEXCore refuses a 16 KiB host).

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <math.h>
#include "loader.h"
#include "emu/emu_bridge.h"

#define EMU_MACHO_RUN_REAL_DL 1
#include "i386_loader_stubs.h"

#define GEN_32BIT
#include "loader.c"
#include "stack.c"
#undef GEN_32BIT

int main(int argc, char** argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: %s MACHO [ARG...]\n", argv[0]);
		return 2;
	}
	volatile double keep_libm = hypot(3.0, 4.0);
	(void)keep_libm;
	int fd = open(argv[1], O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		perror(argv[1]);
		return 1;
	}

	static char* env[] = { "HELLO=world", "FOO=bar", NULL };
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	lr.argc = (size_t)(argc - 1);
	lr.argv = &argv[1];
	lr.envc = 2;
	lr.envp = env;
	lr.kernfd = 77;
	lr.lifetime_pipe = -1;

	load32(fd, false, &lr);
	close(fd);
	if (!lr.emulated_i386 || !lr._32on64 || lr.entry_point == 0) {
		fprintf(stderr, "[emu_i386_macho_run] the loader did not produce an i386 entry point\n");
		return 1;
	}
	fprintf(stderr, "[emu_i386_macho_run] mh 0x%lx, entry 0x%lx, stack top 0x%lx\n", lr.mh, lr.entry_point, lr.stack_top);
	setup_stack32(argv[1], &lr);
	fprintf(stderr, "[emu_i386_macho_run] entry stack pointer 0x%lx\n", lr.stack_top);
	emu_start_main_thread32(&lr);
}
