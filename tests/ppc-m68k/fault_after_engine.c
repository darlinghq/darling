// Copyright (C) 2026 Darling contributors
//
// A PowerPC program makes the 68k engine, which installs a SIGSEGV and SIGBUS handler of its own, and then touches memory that is not
// mapped, as a program does that has a bug: the access must end the process with SIGSEGV (or run the program's own handler), as it does
// where no engine exists, with or without the low-memory window, and never take mldr down. Each case runs in a child process. Built with build.sh like m68k_hostlib.c; prints
// PASS and exits 0.
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <pthread.h>
#include <unistd.h>
#include "emu_m68k.h"

static int failures;
static void check(int ok, const char* what)
{
	if (!ok) { printf("FAIL: %s\n", what); failures++; }
}

static sigjmp_buf env;
static void on_segv(int sig) { (void) sig; siglongjmp(env, 1); }

static void make_engine(void)
{
	uint8_t* low = mmap(NULL, M68K_LOWMEM_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	uint16_t* stubs = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	for (int i = 0; i < 8; i++) stubs[i] = 0x4AFC;
	if (low == MAP_FAILED || m68k_create(M68K_MODEL_68030, (uint32_t) (uintptr_t) low, (uint32_t) (uintptr_t) stubs, 8) == NULL) exit(3);
}

// the low-memory window of a classic process (cfm_host_posix.c's register_lowmem): a Linux system call with the number in r0
static void register_window(void)
{
	uint8_t* backing = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	register uint32_t r0 __asm__("r0") = 0x44430000u;
	register uint32_t r3 __asm__("r3") = (uint32_t) (uintptr_t) backing;
	register uint32_t r4 __asm__("r4") = 0x10000u;
	__asm__ volatile(".long 0x44000022" : "+r"(r3) : "r"(r0), "r"(r4) : "memory", "cr0", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "ctr", "lr");
	if (r3 != 0) exit(4);
}

static volatile uint32_t sink;
static int fetch;  // 1: jump to the address, 0: load from it
static void touch(uintptr_t address)
{
	if (fetch) ((void (*)(void)) address)();
	else sink = *(volatile uint32_t*) address;
}
static void* thread_main(void* p) { touch((uintptr_t) p); return NULL; }
static int in_thread;

// exit status of the child: 0 survived through the handler, else the signal that ended it, +100
static int child(int engine, int window, int handler, uintptr_t address)
{
	pid_t pid = fork();
	if (pid == 0) {
		if (window) register_window();
		if (engine) make_engine();
		if (handler) {
			signal(SIGSEGV, on_segv);
			if (sigsetjmp(env, 1) == 0) { touch(address); _exit(1); }
			_exit(0);
		}
		if (in_thread) {
			pthread_t t;
			pthread_create(&t, NULL, thread_main, (void*) address);
			pthread_join(t, NULL);
			_exit(1);
		}
		touch(address);
		_exit(1);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	return WIFSIGNALED(status) ? 100 + WTERMSIG(status) : WEXITSTATUS(status);
}

int main(void)
{
	// an address that is not mapped and not in the low-memory block; the second one is the kind a load of a code word as a pointer gives
	uintptr_t addresses[] = { 0x80438090u, 0x00F00000u };
	for (int mode = 0; mode < 4; mode++) {
	fetch = mode & 1;
	in_thread = mode >> 1;
	for (int a = 0; a < 2; a++)
		for (int engine = 0; engine < 2; engine++)
			for (int window = 0; window < 2; window++) {
				check(child(engine, window, 0, addresses[a]) == 100 + SIGSEGV, "an unmapped access ends the process with SIGSEGV");
				check(child(engine, window, 1, addresses[a]) == 0, "an unmapped access runs the program's SIGSEGV handler");
			}
	}
	if (!failures) printf("PASS\n");
	return failures != 0;
}
