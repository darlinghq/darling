// Copyright (C) 2026 Lubos Dolezel
//
// After the main thread has ended with pthread_exit() (as dispatch_main() does), another thread watches Mach
// ports with a kqueue and forks. A forked child releases the parent's workloops (with munmap, which tells
// darlingserver) before it has a server connection of its own. Those calls must not go out on a descriptor
// inherited from the parent: they went out on the descriptor number of the ended main thread's connection,
// which a kqueue channel of the parent could have taken meanwhile, and the server then closed that channel.
// Every port must still be reported by the kqueue after the forks.
// Run it in Darling only: a native run on macOS 10.14.4 was followed by a kernel panic.
#include <errno.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/wait.h>
#include <unistd.h>

// from xnu's bsd/pthread/workqueue_syscalls.h (the kqueue_workloop_ctl system call, 530)
struct workloop_params {
	int version;
	int flags;
	uint64_t id;
	int sched_pri;
	int sched_pol;
	int cpu_percent;
	int cpu_refillms;
} __attribute__((packed));
#define WORKLOOP_CTL_SYSCALL 530
#define WORKLOOP_CREATE 0x01
#define WORKLOOP_CREATE_SCHED_PRI 0x01

#define MAX_PORTS 64

static int failures;

static void check(int ok, const char* what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void* worker(void* arg)
{
	(void)arg;
	// let the main thread finish ending, so that its server connection is closed
	usleep(300 * 1000);

	struct workloop_params params = {
		.version = sizeof(params),
		.flags = WORKLOOP_CREATE_SCHED_PRI,
		.id = 0x5eed5eedull,
		.sched_pri = 31,
	};
	// the options argument is 64 bits wide: an int would shift the arguments after it on i386
	check(syscall(WORKLOOP_CTL_SYSCALL, WORKLOOP_CREATE, (uint64_t)0, &params, sizeof(params)) == 0,
		"creating a workloop");

	// Each watched port has a channel of its own, in the descriptor range that also holds the server
	// connections: watch enough of them for one to take the number the main thread's connection had.
	int kq = kqueue();
	check(kq >= 0, "kqueue");
	mach_port_t ports[MAX_PORTS];
	int watched = 0;
	for (; watched < MAX_PORTS; watched++) {
		mach_port_t port = MACH_PORT_NULL;
		if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
			break;
		mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND);
		struct kevent64_s change;
		EV_SET64(&change, port, EVFILT_MACHPORT, EV_ADD | EV_ENABLE, 0, 0, 0, 0, 0);
		if (kevent64(kq, &change, 1, NULL, 0, 0, NULL) != 0) {
			mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
			mach_port_deallocate(mach_task_self(), port);
			break;
		}
		ports[watched] = port;
	}
	check(watched >= 8, "watching ports with the kqueue");

	for (int round = 0; round < 3; round++) {
		pid_t child = fork();
		if (child == 0)
			_exit(0);
		check(child > 0, "fork");
		int status = 0;
		check(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0,
			"the child exits normally");
	}

	for (int i = 0; i < watched; i++) {
		mach_msg_header_t message;
		memset(&message, 0, sizeof(message));
		message.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
		message.msgh_size = sizeof(message);
		message.msgh_remote_port = ports[i];
		message.msgh_id = 0x1234;
		check(mach_msg(&message, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(message), 0, MACH_PORT_NULL, 1000,
			MACH_PORT_NULL) == KERN_SUCCESS, "sending a message to a watched port");
	}

	int reported = 0, broken = 0;
	for (int tries = 0; tries < 20 && reported + broken < watched; tries++) {
		struct kevent64_s events[MAX_PORTS];
		struct timespec timeout = { 1, 0 };
		int count = kevent64(kq, NULL, 0, events, MAX_PORTS, 0, &timeout);
		if (count < 0)
			break;
		for (int i = 0; i < count; i++) {
			if (events[i].filter != EVFILT_MACHPORT || (events[i].flags & (EV_ERROR | EV_EOF))) {
				broken++;
				continue;
			}
			reported++;
			// receive the message so that the port is not reported again
			struct {
				mach_msg_header_t header;
				mach_msg_trailer_t trailer;
			} received;
			mach_msg(&received.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(received),
				(mach_port_t)events[i].ident, 0, MACH_PORT_NULL);
		}
	}
	printf("watched %d ports: %d reported, %d broken\n", watched, reported, broken);
	check(broken == 0 && reported == watched, "every watched port is reported after the forks");

	if (failures == 0)
		puts("PASS: a kqueue keeps working across forks after the main thread ended");
	exit(failures ? 1 : 0);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	pthread_t thread;
	if (pthread_create(&thread, NULL, worker, NULL) != 0) {
		puts("FAIL: pthread_create");
		return 1;
	}
	pthread_exit(NULL);
}
