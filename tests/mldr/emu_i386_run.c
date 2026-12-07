#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Runs a static i386 Linux ELF through mldr's engine and the i386 syscall dispatcher: a stand-in for the loader
// that mldr will have for i386 Mach-O programs. The guest's memory comes from the guest allocator (below 4 GiB,
// nothing reserved at the top), its syscalls (`int $0x80`) go to emu_linux_syscall32_dispatch, and FEXCore comes
// from the shim named by DARLING_EMU_BACKEND (the engine loads it, as mldr does).
//
//   DARLING_EMU_BACKEND=libdarling-fexcore.so emu_i386_run GUEST_ELF [ARG...]
//
// Scope: static ET_EXEC ELF32 programs, one thread, no signals. Build: tests/mldr/build-emu-i386-run.sh. FEXCore
// refuses a host whose page size is not 4 KiB: run it in a 4 KiB-page kernel (a muvm guest on a 16 KiB host).

#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu/emu_bridge.h"
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_syscall32.h"

#define GUEST_STACK_TOP  0xc0000000u
#define GUEST_STACK_SIZE (1u << 20)

static int fail(const char* what)
{
	fprintf(stderr, "[emu_i386_run] %s: %s\n", what, errno ? strerror(errno) : "failed");
	return 1;
}

static long map_guest(struct emu_guest_space32* space, uint32_t addr, uint32_t len, int prot)
{
	return emu_guest32_mmap(space, addr, len, prot, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
}

// Maps the PT_LOAD segments, returns the entry point (0 on failure) and the end of the image in *image_end.
static uint32_t load_elf32(struct emu_guest_space32* space, int fd, uint32_t* image_end)
{
	Elf32_Ehdr eh;
	if (pread(fd, &eh, sizeof(eh), 0) != (ssize_t)sizeof(eh) || memcmp(eh.e_ident, ELFMAG, SELFMAG) != 0 ||
	    eh.e_ident[EI_CLASS] != ELFCLASS32 || eh.e_machine != EM_386 || eh.e_type != ET_EXEC) {
		fprintf(stderr, "[emu_i386_run] not a static i386 ET_EXEC ELF\n");
		return 0;
	}
	*image_end = 0;
	for (unsigned i = 0; i < eh.e_phnum; i++) {
		Elf32_Phdr ph;
		if (pread(fd, &ph, sizeof(ph), eh.e_phoff + (off_t)i * eh.e_phentsize) != (ssize_t)sizeof(ph)) {
			fail("read program header");
			return 0;
		}
		if (ph.p_type != PT_LOAD)
			continue;
		const uint32_t start = ph.p_vaddr & ~4095u;
		const uint32_t end = (ph.p_vaddr + ph.p_memsz + 4095u) & ~4095u;
		if (map_guest(space, start, end - start, PROT_READ | PROT_WRITE) != (long)start) {
			fail("map segment");
			return 0;
		}
		if (pread(fd, (void*)(uintptr_t)ph.p_vaddr, ph.p_filesz, ph.p_offset) != (ssize_t)ph.p_filesz) {
			fail("read segment");
			return 0;
		}
		const int prot = ((ph.p_flags & PF_R) ? PROT_READ : 0) | ((ph.p_flags & PF_W) ? PROT_WRITE : 0) |
			((ph.p_flags & PF_X) ? PROT_EXEC : 0);
		if (mprotect((void*)(uintptr_t)start, end - start, prot) != 0) {
			fail("protect segment");
			return 0;
		}
		if (end > *image_end)
			*image_end = end;
	}
	return eh.e_entry;
}

// A number no kernel has, which the harness answers itself: it tries to start a second guest thread from inside the
// syscall callback, on a host thread that already runs guest code. The engine must refuse (-1) and the guest must go on
// with its syscalls, so the callback of the running thread has to survive the refusal.
#define HARNESS_NESTED_START 0x46455831u
#define HARNESS_CALLBACK32   0x46455832u
#define HARNESS_RET_EDX      0x46455833u
#define HARNESS_RET_X87      0x46455834u

static uint32_t g_escape_returned;
struct host_cb_req { uint32_t fn, arg, out; };
static void* host_cb_worker(void* p) { struct host_cb_req* r = p; r->out = emu_invoke_guest_callback32(r->fn, &r->arg, 1); return NULL; }

static long harness_dispatch(struct emu_i386_state* state)
{
	if (state->eax == HARNESS_NESTED_START) {
		struct emu_i386_state inner;
		memset(&inner, 0, sizeof(inner));
		state->eax = emu_run_thread32(&inner, harness_dispatch) == -1 ? 0 : 1;
		return 0;
	}
	if (state->eax == HARNESS_CALLBACK32) {
		if (state->ebx == 0) {
			const uint32_t args[4] = { state->edx, state->esi, state->edi, state->ebp };
			state->eax = emu_invoke_guest_callback32(state->ecx, args, 4);
		} else if (state->ebx == 1) {
			uint32_t out = 0;
			if (emu_run_callback32(state->ecx, &state->edx, 1, &out, harness_dispatch) != 0)
				out = 0xffffffffu;
			state->eax = out;
		} else if (state->ebx == 2) {
			uint32_t out = 0;
			emu_run_callback32(state->ecx, NULL, 0, &out, harness_dispatch);
			g_escape_returned++;
			state->eax = g_escape_returned;
		} else if (state->ebx == 4) {
			struct host_cb_req req = { state->ecx, state->edx, 0 };
			pthread_t th;
			if (pthread_create(&th, NULL, host_cb_worker, &req) == 0)
				pthread_join(th, NULL);
			state->eax = req.out;
		} else {
			state->eax = g_escape_returned;
		}
		return (long)state->eax;
	}
	if (state->eax == HARNESS_RET_EDX) {
		state->eax = 0x89abcdefu;
		state->edx = 0x01234567u;
		state->ret_flags = EMU_I386_RET_EDX;
		return 0;
	}
	if (state->eax == HARNESS_RET_X87) {
		state->eax = 0;
		state->fpu_ret_bits = ((uint64_t)state->ecx << 32) | state->ebx;
		state->ret_flags = EMU_I386_RET_X87_F64;
		return 0;
	}
	return emu_linux_syscall32_dispatch(state);
}

int main(int argc, char** argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: %s GUEST_ELF [ARG...]\n", argv[0]);
		return 2;
	}
	int fd = open(argv[1], O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return fail(argv[1]);
	struct emu_guest_space32* space = emu_guest32_default();
	uint32_t image_end;
	uint32_t entry = load_elf32(space, fd, &image_end);
	close(fd);
	if (!entry)
		return 1;
	emu_guest32_set_brk(space, image_end);

	if (map_guest(space, GUEST_STACK_TOP - GUEST_STACK_SIZE, GUEST_STACK_SIZE, PROT_READ | PROT_WRITE) < 0)
		return fail("map stack");
	// The System V i386 initial stack: argc, argv[], NULL, envp[] (empty), NULL, auxv (AT_NULL), then the strings.
	uint32_t top = GUEST_STACK_TOP;
	uint32_t arg_at[64];
	int guest_argc = argc - 1 < 63 ? argc - 1 : 63;
	for (int i = 0; i < guest_argc; i++) {
		size_t len = strlen(argv[i + 1]) + 1;
		top -= (uint32_t)len;
		memcpy((void*)(uintptr_t)top, argv[i + 1], len);
		arg_at[i] = top;
	}
	uint32_t words = 1 + (uint32_t)guest_argc + 1 + 1 + 2;
	uint32_t sp = ((top - words * 4) & ~15u);
	uint32_t* p = (uint32_t*)(uintptr_t)sp;
	*p++ = (uint32_t)guest_argc;
	for (int i = 0; i < guest_argc; i++)
		*p++ = arg_at[i];
	*p++ = 0; // argv terminator
	*p++ = 0; // envp terminator
	*p++ = 0; // AT_NULL
	*p++ = 0;

	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eip = entry;
	state.esp = sp;
	state.eflags = 0x202;
	int rc = emu_run_thread32(&state, harness_dispatch);
	fprintf(stderr, "[emu_i386_run] the guest returned from the engine without exiting (rc %d)\n", rc);
	return rc < 0 ? 1 : rc & 0xff;
}
