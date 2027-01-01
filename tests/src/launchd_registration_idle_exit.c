// Copyright (C) 2026 Lubos Dolezel
//
// A service a process registers in its bootstrap stays registered while the process runs, also when nothing else
// keeps the per-user launchd busy for longer than its idle-exit delay (10 s).
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
	mach_port_t port = MACH_PORT_NULL, found = MACH_PORT_NULL;
	char name[128];

	alarm(60);
	snprintf(name, sizeof(name), "org.darlinghq.test.registration-idle-exit.%d", getpid());
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
	mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);
	kern_return_t kr = bootstrap_register(bootstrap_port, name, port);
	if (kr != KERN_SUCCESS) {
		printf("FAIL: register: %x\n", kr);
		return 1;
	}
	for (int second = 0; second <= 25; second++) {
		kr = bootstrap_look_up(bootstrap_port, name, &found);
		if (kr != KERN_SUCCESS) {
			printf("FAIL: look up after %d s: %x\n", second, kr);
			return 1;
		}
		mach_port_deallocate(mach_task_self(), found);
		sleep(1);
	}
	printf("PASS\n");
	return 0;
}
