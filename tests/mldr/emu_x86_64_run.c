#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// The x86_64 counterpart of emu_i386_run.c: runs a static x86_64 Linux ELF through mldr's engine
// (emu_start_main_thread) and the x86_64 syscall dispatcher, to check that the shim still runs 64-bit guests after
// the 32-bit mode was added. A stand-in for mldr's loader; scope: static ET_EXEC ELF64, no signals.
//
//   DARLING_EMU_BACKEND=libdarling-fexcore.so emu_x86_64_run GUEST_ELF [ARG...]
//
// Build: tests/mldr/build-emu-i386-run.sh. Run in a 4 KiB-page kernel (FEXCore refuses 16 KiB hosts).

#include <elf.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "loader.h"
#include "emu/emu_bridge.h"

int main(int argc, char** argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: %s GUEST_ELF [ARG...]\n", argv[0]);
		return 2;
	}
	int fd = open(argv[1], O_RDONLY | O_CLOEXEC);
	Elf64_Ehdr eh;
	if (fd < 0 || pread(fd, &eh, sizeof(eh), 0) != (ssize_t)sizeof(eh) || memcmp(eh.e_ident, ELFMAG, SELFMAG) != 0 ||
	    eh.e_ident[EI_CLASS] != ELFCLASS64 || eh.e_machine != EM_X86_64 || eh.e_type != ET_EXEC) {
		fprintf(stderr, "[emu_x86_64_run] %s is not a static x86_64 ET_EXEC ELF\n", argv[1]);
		return 1;
	}
	for (unsigned i = 0; i < eh.e_phnum; i++) {
		Elf64_Phdr ph;
		if (pread(fd, &ph, sizeof(ph), (off_t)(eh.e_phoff + i * eh.e_phentsize)) != (ssize_t)sizeof(ph))
			return 1;
		if (ph.p_type != PT_LOAD)
			continue;
		const uint64_t start = ph.p_vaddr & ~4095ull, end = (ph.p_vaddr + ph.p_memsz + 4095) & ~4095ull;
		if (mmap((void*)start, end - start, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED ||
		    pread(fd, (void*)ph.p_vaddr, ph.p_filesz, (off_t)ph.p_offset) != (ssize_t)ph.p_filesz ||
		    mprotect((void*)start, end - start, ((ph.p_flags & PF_R) ? PROT_READ : 0) | ((ph.p_flags & PF_W) ? PROT_WRITE : 0) |
			((ph.p_flags & PF_X) ? PROT_EXEC : 0)) != 0) {
			perror("[emu_x86_64_run] map segment");
			return 1;
		}
	}
	close(fd);

	const size_t stack_size = 1 << 20;
	uint8_t* stack = mmap(NULL, stack_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (stack == MAP_FAILED)
		return 1;
	// argc, argv[], NULL, envp (empty) NULL, auxv AT_NULL, then the strings.
	uint8_t* top = stack + stack_size;
	uint64_t arg_at[64];
	int n = argc - 1 < 63 ? argc - 1 : 63;
	for (int i = 0; i < n; i++) {
		top -= strlen(argv[i + 1]) + 1;
		memcpy(top, argv[i + 1], strlen(argv[i + 1]) + 1);
		arg_at[i] = (uint64_t)(uintptr_t)top;
	}
	uint64_t* sp = (uint64_t*)((uintptr_t)(top - (1 + n + 1 + 1 + 2) * 8) & ~15ull);
	uint64_t* p = sp;
	*p++ = (uint64_t)n;
	for (int i = 0; i < n; i++)
		*p++ = arg_at[i];
	*p++ = 0;
	*p++ = 0;
	*p++ = 0;
	*p++ = 0;

	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	lr.entry_point = eh.e_entry;
	lr.stack_top = (unsigned long)(uintptr_t)sp;
	emu_start_main_thread(&lr);
}
