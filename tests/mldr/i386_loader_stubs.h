#ifndef _TESTS_MLDR_I386_LOADER_STUBS_H_
#define _TESTS_MLDR_I386_LOADER_STUBS_H_

// What mldr.c provides to loader.c and stack.c, for the tests that include them directly (emu_i386_macho_run.c,
// i386_loader.c). Include this after the headers it uses and before loader.c; setup_space() is the one part of mldr.c's
// i386 path that matters here, and it only calls emu_space32_setup().
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "loader.h"
#include "exec_policy.h"
#include "elfcalls/elfcalls.h"
#include "emu/emu_space32.h"

#define PAGE_SIZE ((size_t) sysconf(_SC_PAGESIZE))
#define PAGE_ALIGN(x) (x & ~(PAGE_SIZE-1))

// The definitions mldr.c provides to loader.c and stack.c.
static int code_signing_gate(int fd, uint64_t image_offset, struct load_results* lr)
{
	(void) image_offset; (void) lr;
	return fd;
}

static void seal_segment(const char* name, uintptr_t address, uint64_t file_size, int prot)
{
	(void) name; (void) address; (void) file_size; (void) prot;
}

static void setup_space(struct load_results* lr, bool is_64_bit)
{
	if (is_64_bit || !lr->emulated_i386) {
		fprintf(stderr, "[emu_i386_macho_run] the loader did not ask for an i386 guest space\n");
		exit(1);
	}
	emu_space32_setup(lr, PAGE_SIZE * 16);
}

// A dynamic linker named by the image is loaded by the same function, as mldr's load() does for an i386 image.
void load32(int fd, bool expect_dylinker, struct load_results* lr);
static void load(const char* path, cpu_type_t cpu, bool expect_dylinker, char** argv, struct load_results* lr)
{
	(void) cpu; (void) argv;
	int fd = open(path, O_RDONLY);
	if (fd < 0) {
		fprintf(stderr, "Cannot open %s: %s\n", path, strerror(errno));
		exit(1);
	}
	load32(fd, expect_dylinker, lr);
	close(fd);
}

static void* compatible_mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
{
	return mmap(addr, length, prot, flags, fd, offset);
}

static int native_prot(int prot)
{
	int out = 0;
	if (prot & VM_PROT_READ)
		out |= PROT_READ;
	if (prot & VM_PROT_WRITE)
		out |= PROT_WRITE;
	if (prot & VM_PROT_EXECUTE)
		out |= PROT_EXEC;
	return out;
}

// The host's elf_calls: what the i386 guest's table is tested against.
static struct sockaddr_un g_stub_socket = { AF_UNIX, "/guest-test-socket" };
static const void* stub_socket_address(void) { return &g_stub_socket; }
static int stub_per_thread_socket(void) { return 41; }
static int stub_get_errno(void) { return errno; }
static void stub_exit(int status) { _exit(status); }
static int stub_native_fork(void) { pid_t p = fork(); return p < 0 ? -errno : (int)p; }
static int g_stub_postfork_called;
static void stub_postfork_child(void) { g_stub_postfork_called++; }

#ifdef EMU_MACHO_RUN_REAL_DL
#include <dlfcn.h>
static void* stub_dlopen(const char* path) { return dlopen(path, RTLD_LAZY | RTLD_LOCAL); }
#endif

void elfcalls_make(struct elf_calls* calls)
{
	memset(calls, 0, sizeof(*calls));
	calls->exit = stub_exit;
	calls->sysconf = sysconf;
	calls->get_errno = stub_get_errno;
	calls->dserver_socket_address = stub_socket_address;
	calls->dserver_per_thread_socket = stub_per_thread_socket;
	calls->native_fork = stub_native_fork;
	calls->postfork_child = stub_postfork_child;
#ifdef EMU_MACHO_RUN_REAL_DL
	calls->dlopen = stub_dlopen;
	calls->dlclose = dlclose;
	calls->dlsym = dlsym;
	calls->dlerror = dlerror;
#endif
}

#endif
