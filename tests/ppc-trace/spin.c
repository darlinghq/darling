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

// A PowerPC program for the program counter dump of mldr (DARLING_PPC_TRACE=pcdump, emu/ppc/emu_ppc_trace.h): the main
// thread and a second one spin in nested function calls (guest code that makes no system call), another thread waits in a
// read(2) that never returns (mldr's code for a system call): three threads, and a signal handler of the program itself (SIGALRM) ends the
// program after a number of seconds, which shows that the dump leaves the guest's own signals alone.
//
//   ppc_trace_spin <seconds> [signal]     spins for <seconds> seconds; with "signal", the program asks for a dump once, as a
//                                         person would with kill(1), by sending its own process the signal that mldr
//                                         reserves for it (SIGRTMAX of the host), with the raw system call a Darwin program
//                                         has no other way to make
//   ppc_trace_spin quick                  prints a line and exits (for the checks that nothing is traced)
//
// It prints "ready" once its threads run, and "done" if the alarm ends it.
#define _XOPEN_SOURCE 600
#define _DARWIN_C_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile unsigned long counter;
static int pipe_fds[2];

__attribute__((noinline)) static unsigned long spin_leaf(unsigned n)
{
	unsigned long x = 0;
	for (unsigned i = 0; i < n; i++)
		x += (unsigned long)i * 3;
	counter += x;
	return x;
}

__attribute__((noinline)) static unsigned long spin_middle(unsigned n)
{
	return spin_leaf(n) + 1;
}

__attribute__((noinline)) static unsigned long spin_top(unsigned n)
{
	return spin_middle(n) + 1;
}

static void* spinner(void* unused)
{
	(void)unused;
	for (;;)
		spin_top(1000);
}

static void* reader(void* unused)
{
	char c;
	(void)unused;
	read(pipe_fds[0], &c, 1);
	return NULL;
}

static void on_alarm(int sig)
{
	(void)sig;
	write(1, "done\n", 5);
	_exit(0);
}

// i386 Linux system call numbers, which the guest's libsystem_kernel makes with "sc 1" (emu/ppc/emu_ppc.h)
#define LINUX_GETPID 20
#define LINUX_KILL 37
#define LINUX_SIGRTMAX 64

static long linux_call2(long number, long a, long b)
{
	register long r0 __asm__("r0") = number;
	register long r3 __asm__("r3") = a;
	register long r4 __asm__("r4") = b;
	__asm__ volatile(".long 0x44000022" : "+r"(r3) : "r"(r0), "r"(r4)
		: "memory", "cr0", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "ctr", "lr");
	return r3;
}

int main(int argc, char** argv)
{
	if (argc >= 2 && strcmp(argv[1], "quick") == 0) {
		printf("quick\n");
		return 0;
	}
	const unsigned seconds = argc >= 2 ? (unsigned)atoi(argv[1]) : 3;
	const int ask_for_dump = argc >= 3 && strcmp(argv[2], "signal") == 0;
	pthread_t thread;
	if (pipe(pipe_fds) != 0 || pthread_create(&thread, NULL, reader, NULL) != 0 ||
		pthread_create(&thread, NULL, spinner, NULL) != 0) {
		printf("cannot start threads\n");
		return 1;
	}
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_handler = on_alarm;
	sigaction(SIGALRM, &act, NULL);
	alarm(seconds);
	usleep(200000);
	printf("ready\n");
	fflush(stdout);
	if (ask_for_dump) {
		// a little after the threads started, and then keep spinning
		usleep(300000);
		linux_call2(LINUX_KILL, linux_call2(LINUX_GETPID, 0, 0), LINUX_SIGRTMAX);
	}
	for (;;)
		spin_top(1000);
}
