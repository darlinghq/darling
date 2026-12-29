// Copyright (C) 2026 Lubos Dolezel
//
// A send right to a port whose receive right is immovable can be stored as a
// thread's special port: only an immovable send right is refused (xnu-12377,
// ipc_can_stash_naked_send()).
// Prints OK, or the failures with a non-zero exit status.
#include <mach/mach.h>
#include <mach/thread_special_ports.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

static void* park(void* arg)
{
	for (;;)
		pause();
}

int main(void)
{
	pthread_t thread;
	mach_port_t port = MACH_PORT_NULL;
	mach_port_options_t options = {0};

	options.flags = MPO_CONTEXT_AS_GUARD | MPO_STRICT | MPO_IMMOVABLE_RECEIVE | MPO_INSERT_SEND_RIGHT;
	kern_return_t kr = mach_port_construct(mach_task_self(), &options, 0x1234, &port);
	if (kr != KERN_SUCCESS) {
		printf("FAIL: mach_port_construct: %d\n", kr);
		return 1;
	}
	if (pthread_create(&thread, NULL, park, NULL))
		return 2;
	kr = thread_set_special_port(pthread_mach_thread_np(thread), THREAD_KERNEL_PORT, port);
	if (kr != KERN_SUCCESS) {
		printf("FAIL: thread_set_special_port: %d\n", kr);
		return 1;
	}
	printf("OK\n");
	return 0;
}
