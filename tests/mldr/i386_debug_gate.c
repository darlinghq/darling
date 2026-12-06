/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// What a debugger does to an i386 program at the places where i386 code that runs in process calls into mldr (the
// gate page, which takes the place of the library code that such a call runs on macOS; a named semaphore's
// sem_trywait() is one):
// A. single-stepping (the trap flag) through calls into mldr goes on in the i386 code they return to;
// B. while the program is stopped in an exception, a debugger in another process plants a breakpoint in the gate's
//    code and removes it again, as debugserver does (mach_vm_protect to make the page writable, mach_vm_write,
//    mach_vm_protect back to read and execute); the program, which makes those changes itself in Darling, goes on
//    and keeps calling into mldr. The breakpoint is where lldb's step-out puts it: the gate's return trampoline of
//    callbacks (a breakpoint in the call trampoline cannot be hit: Darling's own exception handling in the program
//    calls into mldr).
// It builds for x86_64 too, where A checks the same through the system's own code and B does not apply.
//
// Build (host clang and ld64, Darling's SDK):
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Wall -O1 -o debug_gate32 i386_debug_gate.c
// Run: darling shell /Volumes/SystemRoot/path/to/debug_gate32

#include <dlfcn.h>
#include <fcntl.h>
#include <semaphore.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	fflush(stdout); if (!ok_) failures++; } while (0)

#if defined(__i386__)
#define UC_PC(uc) ((uc)->uc_mcontext->__ss.__eip)
#else
#define UC_PC(uc) ((uc)->uc_mcontext->__ss.__rip)
#endif

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(2);
}

//
// A: single-stepping through calls into mldr
//

static volatile int steps;
static volatile uintptr_t last_pc;
static sem_t* sem;

static void on_trap(int sig, siginfo_t* info, void* ucv)
{
	(void) sig;
	(void) info;
	ucontext_t* uc = ucv;
	steps++;
	last_pc = (uintptr_t) UC_PC(uc);
}

static inline void set_trap_flag(void)
{
#if defined(__i386__)
	__asm__ volatile("pushfl; orl $0x100, (%%esp); popfl" ::: "memory", "cc");
#else
	__asm__ volatile("pushfq; orq $0x100, (%%rsp); popfq" ::: "memory", "cc");
#endif
}

static inline void clear_trap_flag(void)
{
#if defined(__i386__)
	__asm__ volatile("pushfl; andl $~0x100, (%%esp); popfl" ::: "memory", "cc");
#else
	__asm__ volatile("pushfq; andq $~0x100, (%%rsp); popfq" ::: "memory", "cc");
#endif
}

static __attribute__((noinline)) int stepped_calls(void)
{
	set_trap_flag();
	int r = sem_post(sem);
	r += sem_trywait(sem);
	clear_trap_flag();
	return r;
}
static __attribute__((noinline)) void stepped_calls_end(void) { __asm__ volatile(""); }

static sem_t* open_semaphore(void)
{
	char name[32];
	snprintf(name, sizeof(name), "/dbggate%d", (int) getpid());
	sem_t* s = sem_open(name, O_CREAT | O_EXCL, 0600, 0);
	sem_unlink(name);
	return s;
}

static void test_single_step(void)
{
	pid_t pid = fork();
	if (pid == 0) {
		sem = open_semaphore();
		if (sem == SEM_FAILED)
			_exit(10);
		struct sigaction sa;
		memset(&sa, 0, sizeof(sa));
		sa.sa_sigaction = on_trap;
		sa.sa_flags = SA_SIGINFO;
		sigaction(SIGTRAP, &sa, NULL);
		int r = stepped_calls();
		printf("    %d single steps; the last at %p (stepped_calls() is %p)\n", steps, (void*) last_pc, (void*) stepped_calls);
		fflush(stdout);
		if (r != 0)
			_exit(11);
		if (steps < 10)
			_exit(12);
		// the trap of the last stepped instruction (the one that clears the flag) is in stepped_calls(): stepping
		// went on in i386 code after the calls returned
		if (!(last_pc > (uintptr_t) stepped_calls && last_pc < (uintptr_t) stepped_calls_end))
			_exit(13);
		_exit(0);
	}
	int st = 0;
	waitpid(pid, &st, 0);
	CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0,
		"single-stepping through calls into a named semaphore goes on after them (child %s %d; 11: a call failed, "
		"12: too few steps, 13: the last step was elsewhere)",
		WIFEXITED(st) ? "exit" : "signal", WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st));
}

//
// B: a breakpoint in the gate's code, planted by a debugger in another process
//

#if defined(__i386__)
#pragma pack(push, 4)
typedef struct {
	mach_msg_header_t head;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t thread;
	mach_msg_port_descriptor_t task;
	NDR_record_t ndr;
	exception_type_t exception;
	mach_msg_type_number_t code_count;
	int64_t code[2];
	char trailer[64];
} exc_request_t;

typedef struct {
	mach_msg_header_t head;
	NDR_record_t ndr;
	kern_return_t ret;
} exc_reply_t;
#pragma pack(pop)

// what a debugger does to change code: make the page writable (it loses execute permission meanwhile), write, and
// make it executable again
static kern_return_t poke(task_t task, mach_vm_address_t addr, uint8_t value)
{
	const mach_vm_address_t page = addr & ~(mach_vm_address_t)(vm_page_size - 1);
	kern_return_t kr = mach_vm_protect(task, page, vm_page_size, FALSE, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY);
	if (kr != KERN_SUCCESS)
		return kr;
	kr = mach_vm_write(task, addr, (vm_offset_t) &value, 1);
	kern_return_t kr2 = mach_vm_protect(task, page, vm_page_size, FALSE, VM_PROT_READ | VM_PROT_EXECUTE);
	return kr != KERN_SUCCESS ? kr : kr2;
}

// The first instruction of the gate's code a call into mldr runs (its far call into 64-bit code, lcall *%fs:...):
// single-step into sem_trywait() until code outside every image that starts with it, then stop stepping.
static volatile uintptr_t gate_pc;

static void find_gate(int sig, siginfo_t* info, void* ucv)
{
	(void) sig;
	(void) info;
	ucontext_t* uc = ucv;
	const uintptr_t pc = (uintptr_t) UC_PC(uc);
	Dl_info dl;
	if (gate_pc || dladdr((void*) pc, &dl))
		return;
	const uint8_t* code = (const uint8_t*) pc;
	if (code[0] != 0x64 || code[1] != 0xff || code[2] != 0x1d)
		return;
	gate_pc = pc;
	uc->uc_mcontext->__ss.__eflags &= ~0x100u;
}

static void test_patching_the_gate(void)
{
	int to_parent[2], to_child[2];
	pipe(to_parent);
	pipe(to_child);
	pid_t pid = fork();
	if (pid == 0) {
		sem = open_semaphore();
		struct sigaction sa;
		memset(&sa, 0, sizeof(sa));
		sa.sa_sigaction = find_gate;
		sa.sa_flags = SA_SIGINFO;
		sigaction(SIGTRAP, &sa, NULL);
		set_trap_flag();
		sem_trywait(sem);
		clear_trap_flag();
		signal(SIGTRAP, SIG_DFL);
		// the return trampoline of callbacks, ljmp *%fs:<exit far pointer>, follows the call trampoline
		static const uint8_t ljmp_fs[3] = { 0x64, 0xff, 0x2d };
		uint32_t addr = 0;
		for (uint32_t off = 0; gate_pc && off < 256 && !addr; off++) {
			if (memcmp((const void*)(gate_pc + off), ljmp_fs, sizeof(ljmp_fs)) == 0)
				addr = (uint32_t) gate_pc + off;
		}
		uint8_t code[8] = { 0 };
		if (addr)
			memcpy(code, (const void*)(uintptr_t) addr, sizeof(code));
		write(to_parent[1], &addr, sizeof(addr));
		write(to_parent[1], code, sizeof(code));
		char c;
		read(to_child[0], &c, 1); // the debugger is ready
		// stopped in an exception, as at a debugger's breakpoint; the debugger plants and removes its breakpoint
		__asm__ volatile("int3");
		// calls into mldr run the gate's code
		sem_post(sem);
		_exit(sem_trywait(sem) == 0 ? 0 : 3);
	}

	alarm(30);
	uint32_t gate = 0;
	uint8_t code[8] = { 0 };
	read(to_parent[0], &gate, sizeof(gate));
	read(to_parent[0], code, sizeof(code));
	CHECK(gate != 0, "the gate's return trampoline is at %#x (%02x %02x %02x %02x %02x %02x %02x %02x)", gate, code[0], code[1], code[2],
		code[3], code[4], code[5], code[6], code[7]);

	task_t task;
	kern_return_t kr = task_for_pid(mach_task_self(), pid, &task);
	CHECK(kr == KERN_SUCCESS, "task_for_pid: %d", kr);
	mach_port_t port;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
	mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);
	kr = task_set_exception_ports(task, EXC_MASK_BREAKPOINT, port, (exception_behavior_t)(EXCEPTION_DEFAULT | MACH_EXCEPTION_CODES), THREAD_STATE_NONE);
	CHECK(kr == KERN_SUCCESS, "task_set_exception_ports: %d", kr);
	write(to_child[1], "g", 1);

	// the child's own int3
	exc_request_t req;
	memset(&req, 0, sizeof(req));
	kr = mach_msg(&req.head, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(req), port, 10000, MACH_PORT_NULL);
	CHECK(kr == KERN_SUCCESS && req.exception == EXC_BREAKPOINT, "the child stopped at its int3: kr %d exception %d", kr, req.exception);

	uint8_t original = 0;
	mach_vm_size_t got = 0;
	kr = mach_vm_read_overwrite(task, gate, 1, (mach_vm_address_t)(uintptr_t) &original, &got);
	CHECK(kr == KERN_SUCCESS && got == 1 && original == code[0], "reading the trampoline: %d (%02x)", kr, original);
	kr = poke(task, gate, 0xcc);
	CHECK(kr == KERN_SUCCESS, "planting a breakpoint there: %d", kr);
	uint8_t planted = 0;
	kr = mach_vm_read_overwrite(task, gate, 1, (mach_vm_address_t)(uintptr_t) &planted, &got);
	CHECK(kr == KERN_SUCCESS && planted == 0xcc, "the breakpoint reads back: %d (%02x)", kr, planted);
	kr = poke(task, gate, original);
	CHECK(kr == KERN_SUCCESS, "removing the breakpoint: %d", kr);

	// let the child go on from its int3
	{
		exc_reply_t reply;
		memset(&reply, 0, sizeof(reply));
		reply.head.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(req.head.msgh_bits), 0);
		reply.head.msgh_remote_port = req.head.msgh_remote_port;
		reply.head.msgh_size = sizeof(reply);
		reply.head.msgh_id = req.head.msgh_id + 100;
		reply.ndr = NDR_record;
		reply.ret = KERN_SUCCESS;
		mach_msg(&reply.head, MACH_SEND_MSG, sizeof(reply), 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
	}

	int st = 0;
	waitpid(pid, &st, 0);
	CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0, "the child went on and exited normally (%s %d)",
		WIFEXITED(st) ? "exit" : "signal", WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st));
	alarm(0);
}
#endif

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, on_alarm);
	test_single_step();
#if defined(__i386__)
	test_patching_the_gate();
#endif
	printf("%s: %d failure(s)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
