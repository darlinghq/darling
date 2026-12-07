// Copyright (C) 2026 Lubos Dolezel
//
// libnotify from a ppc task (and the same checks from an x86_64 one): posting, check and Mach port registrations,
// the state of a name, and notifications between a ppc and an x86_64 process. notifyd is an x86_64 process, so every
// request and reply crosses the byte order.
//
//   notify                  the checks in this process
//   notify <peer>           the same, then runs <peer> post <name> and waits for that notification
//   notify post <name>      posts <name> (the peer's part)
#include <notify.h>
#include <mach/mach.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } else printf("ok: %s\n", #c); } while (0)

// Receives one notification message on port; its ID is the token of the registration
static int receive(mach_port_t port, mach_msg_timeout_t timeout)
{
	struct {
		mach_msg_header_t header;
		char space[128];
	} msg;
	memset(&msg, 0, sizeof(msg));
	if (mach_msg(&msg.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(msg), port, timeout, MACH_PORT_NULL)
			!= MACH_MSG_SUCCESS)
		return -1;
	return msg.header.msgh_id;
}

// notify_post does not wait for notifyd: a check registration sees the post a moment later
static int checkedWithin(int token, int seconds)
{
	for (int i = 0; i < seconds * 100; i++)
	{
		int check = 0;
		if (notify_check(token, &check) != NOTIFY_STATUS_OK)
			return 0;
		if (check)
			return 1;
		usleep(10000);
	}
	return 0;
}

int main(int argc, char** argv)
{
	if (argc == 3 && strcmp(argv[1], "post") == 0)
		return notify_post(argv[2]) == NOTIFY_STATUS_OK ? 0 : 1;

	char name[64], other[64], peer_name[64];
	snprintf(name, sizeof(name), "org.darlinghq.test.notify.%d", (int) getpid());
	snprintf(other, sizeof(other), "org.darlinghq.test.notify.other.%d", (int) getpid());
	snprintf(peer_name, sizeof(peer_name), "org.darlinghq.test.notify.peer.%d", (int) getpid());

	// check registrations see posts
	int check_token = -1, check = -1;
	CHECK(notify_register_check(name, &check_token) == NOTIFY_STATUS_OK);
	// true the first time after the registration
	CHECK(notify_check(check_token, &check) == NOTIFY_STATUS_OK && check == 1);
	CHECK(notify_check(check_token, &check) == NOTIFY_STATUS_OK && check == 0);
	CHECK(notify_post(name) == NOTIFY_STATUS_OK);
	CHECK(checkedWithin(check_token, 5));
	CHECK(notify_check(check_token, &check) == NOTIFY_STATUS_OK && check == 0);

	// Mach port registrations: a new port, then a second name on the same port; the message ID is the token
	mach_port_t port = MACH_PORT_NULL;
	int port_token = -1, other_token = -1;
	CHECK(notify_register_mach_port(name, &port, 0, &port_token) == NOTIFY_STATUS_OK && MACH_PORT_VALID(port));
	CHECK(notify_register_mach_port(other, &port, NOTIFY_REUSE, &other_token) == NOTIFY_STATUS_OK
		&& other_token != port_token);
	CHECK(notify_post(other) == NOTIFY_STATUS_OK);
	CHECK(receive(port, 5000) == other_token);
	CHECK(notify_post(name) == NOTIFY_STATUS_OK);
	CHECK(receive(port, 5000) == port_token);
	CHECK(receive(port, 200) == -1);

	// the state of a name: 64 bits, which keep their value across the byte order
	uint64_t state = 0;
	CHECK(notify_set_state(check_token, 0x0123456789abcdefULL) == NOTIFY_STATUS_OK);
	CHECK(notify_get_state(port_token, &state) == NOTIFY_STATUS_OK && state == 0x0123456789abcdefULL);

	CHECK(notify_cancel(other_token) == NOTIFY_STATUS_OK);
	CHECK(notify_post(other) == NOTIFY_STATUS_OK);
	CHECK(receive(port, 200) == -1);
	CHECK(notify_cancel(port_token) == NOTIFY_STATUS_OK && notify_cancel(check_token) == NOTIFY_STATUS_OK);
	CHECK(notify_cancel(check_token) == NOTIFY_STATUS_INVALID_TOKEN);

	if (argc == 2)
	{
		// a process of the other architecture posts a name this one waits for
		mach_port_t peer_port = MACH_PORT_NULL;
		int peer_token = -1;
		CHECK(notify_register_mach_port(peer_name, &peer_port, 0, &peer_token) == NOTIFY_STATUS_OK);
		char* args[] = { argv[1], "post", peer_name, NULL };
		pid_t pid;
		int status = -1;
		CHECK(posix_spawn(&pid, argv[1], NULL, NULL, args, environ) == 0);
		CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
		CHECK(receive(peer_port, 10000) == peer_token);
	}

	printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
	return failures != 0;
}
