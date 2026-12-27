// Copyright (C) 2026 Darling developers
//
// LaunchServices keeps the port on which a process answers accessibility requests (LSAccessibility.c, LSDProtocol.h).
// This is Darling's own interface. A port is found under the process that checked it in, as the audit trailer of its
// message names it, whatever the message says, and until the port dies or the process ends.
// Runs without arguments, on x86_64 and i386. The other modes are for the processes it starts.
// Prints OK, or one line per failure with a non-zero exit status.

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../../src/frameworks/CoreServices/src/LaunchServices/LSDMach.c"

extern char **environ;

static void (*checkIn)(mach_port_t);
static OSStatus (*copyPort)(pid_t, CFTimeInterval, mach_port_t *, UInt32 *);
static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

enum { PING = 0x1234, NOT_FOUND = -600 };

static mach_port_t newPort(void)
{
	mach_port_t port = MACH_PORT_NULL;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
	return port;
}

static void destroyPort(mach_port_t port)
{
	mach_port_mod_refs(mach_task_self(), port, MACH_PORT_RIGHT_RECEIVE, -1);
}

static OSStatus find(pid_t pid, mach_port_t *port, UInt32 *version)
{
	*port = MACH_PORT_NULL;
	*version = 0;
	return copyPort(pid, 5, port, version);
}

// Waits a while for a registration to come (or go)
static Boolean waitFor(pid_t pid, Boolean present)
{
	for (int i = 0; i < 100; i++) {
		mach_port_t port;
		UInt32 version;
		if ((find(pid, &port, &version) == noErr) == present) {
			if (present)
				mach_port_deallocate(mach_task_self(), port);
			return true;
		}
		usleep(50000);
	}
	return false;
}

static UInt32 ownVersion(void)
{
	audit_token_t token = {{0}};
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t)&token, &count);
	return token.val[7];
}

static kern_return_t ping(mach_port_t port)
{
	mach_msg_header_t message = { MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), sizeof message, port, 0, 0, PING };
	return mach_msg(&message, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof message, 0, 0, 5000, 0);
}

static Boolean pinged(mach_port_t port, mach_msg_timeout_t timeout)
{
	struct { mach_msg_header_t header; char rest[4096]; } message;
	return mach_msg(&message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof message, port, timeout, 0) ==
		MACH_MSG_SUCCESS && message.header.msgh_id == PING;
}

static pid_t start(char *program, char *mode, char *argument)
{
	pid_t pid = 0;
	char *arguments[] = { program, mode, argument, NULL };
	return posix_spawn(&pid, program, NULL, NULL, arguments, environ) == 0 ? pid : 0;
}

static int exitStatus(pid_t pid)
{
	int status = 0;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : 100 + WTERMSIG(status);
}

// Checks a port in and says that it belongs to the process with the given pid. Succeeds if a message comes to the port.
static int runLiar(pid_t claimed)
{
	mach_port_t port = newPort();
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetString(request, LSD_KEY_OP, LSD_OP_AX_CHECKIN);
	lsdMachSetInt64(request, LSD_KEY_PID, claimed);
	lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, port, MACH_MSG_TYPE_MAKE_SEND, 0, NULL);
	return pinged(port, 20000) ? 0 : 1;
}

// Takes launchservicesd's name in its own session, then uses the functions
static int runImpostor(void)
{
	mach_port_t impostor = newPort(), byName = MACH_PORT_NULL, port, found;
	UInt32 version;

	mach_port_insert_right(mach_task_self(), impostor, impostor, MACH_MSG_TYPE_MAKE_SEND);
	CHECK(bootstrap_register(bootstrap_port, LSD_MACH_SERVICE_NAME, impostor) == KERN_SUCCESS);
	CHECK(bootstrap_look_up(bootstrap_port, LSD_MACH_SERVICE_NAME, &byName) == KERN_SUCCESS && byName == impostor);

	port = newPort();
	checkIn(port);
	CHECK(find(getpid(), &found, &version) == noErr && found == port);
	struct { mach_msg_header_t header; char rest[4096]; } message;
	CHECK(mach_msg(&message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof message, impostor, 200, 0) ==
		MACH_RCV_TIMED_OUT);
	return failures;
}

typedef struct { mach_msg_header_t header; mach_msg_body_t body; mach_msg_port_descriptor_t port; } PortMessage;

// Checks a port in, gives it to the process that registered the name, and ends
static int runGiver(char *name)
{
	mach_port_t receiver = MACH_PORT_NULL, port = newPort();

	if (bootstrap_look_up(bootstrap_port, name, &receiver) != KERN_SUCCESS)
		return 1;
	checkIn(port);
	if (!waitFor(getpid(), true))
		return 2;
	PortMessage message = { { MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), sizeof message, receiver },
		{ 1 }, { .name = port, .disposition = MACH_MSG_TYPE_MOVE_RECEIVE, .type = MACH_MSG_PORT_DESCRIPTOR } };
	return mach_msg(&message.header, MACH_SEND_MSG, sizeof message, 0, 0, 0, 0) == MACH_MSG_SUCCESS ? 0 : 3;
}

int main(int argc, char **argv)
{
	mach_port_t port, second, found;
	UInt32 version;
	pid_t child;
	char self[16];

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(100);
	void *library = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
	checkIn = dlsym(library, "_LSCheckInAccessibilityPort");
	copyPort = dlsym(library, "_LSCopyAccessibilityPort");
	if (checkIn == NULL || copyPort == NULL) {
		printf("FAIL: LaunchServices has no accessibility ports\n");
		return 1;
	}
	if (argc > 2 && strcmp(argv[1], "giver") == 0)
		return runGiver(argv[2]);
	if (argc > 2)
		return runLiar(atoi(argv[2]));
	if (argc > 1)
		return runImpostor();

	// The own port, and none before that
	CHECK(find(getpid(), &found, &version) == NOT_FOUND && found == MACH_PORT_NULL);
	port = newPort();
	checkIn(port);
	CHECK(find(getpid(), &found, &version) == noErr && found == port && version == ownVersion() && version != 0);

	// Again the same one, then another one
	checkIn(port);
	CHECK(find(getpid(), &found, &version) == noErr && found == port);
	second = newPort();
	checkIn(second);
	CHECK(find(getpid(), &found, &version) == noErr && found == second);
	destroyPort(port);
	usleep(300000);
	CHECK(find(getpid(), &found, &version) == noErr && found == second);

	// No process, no server, a process without a port
	CHECK(find(0, &found, &version) == NOT_FOUND && find(-1, &found, &version) == NOT_FOUND);
	CHECK(find(999999, &found, &version) == NOT_FOUND && find(1, &found, &version) == NOT_FOUND);

	// Another process, which says it is this one
	snprintf(self, sizeof self, "%d", getpid());
	child = start(argv[0], "liar", self);
	CHECK(child > 0 && waitFor(child, true));
	CHECK(find(getpid(), &found, &version) == noErr && found == second);
	CHECK(find(child, &found, &version) == noErr && found != second && version != ownVersion());
	CHECK(ping(found) == KERN_SUCCESS);
	CHECK(exitStatus(child) == 0);
	CHECK(waitFor(child, false));

	// A killed one
	child = start(argv[0], "liar", self);
	CHECK(waitFor(child, true));
	kill(child, SIGKILL);
	exitStatus(child);
	CHECK(waitFor(child, false));

	// One that ended while its port lives on in this process
	char name[64];
	mach_port_t receiver = newPort();
	mach_port_insert_right(mach_task_self(), receiver, receiver, MACH_MSG_TYPE_MAKE_SEND);
	snprintf(name, sizeof name, "org.darlinghq.test.accessibility-ports.%d", getpid());
	CHECK(bootstrap_register(bootstrap_port, name, receiver) == KERN_SUCCESS);
	child = start(argv[0], "giver", name);
	struct { PortMessage message; char trailer[64]; } moved;
	CHECK(mach_msg(&moved.message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof moved, receiver, 5000, 0) == MACH_MSG_SUCCESS);
	mach_port_type_t type = 0;
	CHECK(mach_port_type(mach_task_self(), moved.message.port.name, &type) == KERN_SUCCESS && (type & MACH_PORT_TYPE_RECEIVE));
	CHECK(waitFor(child, false)); // before it is waited for, and after
	CHECK(exitStatus(child) == 0);
	CHECK(find(child, &found, &version) == NOT_FOUND);

	child = start(argv[0], "impostor", NULL);
	CHECK(exitStatus(child) == 0);

	// Requests that make no sense do no harm: an operation that is no string, no port, a receive right
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	mach_port_t given = newPort();
	lsdMachSetInt64(request, LSD_KEY_OP, 1);
	lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, MACH_PORT_NULL, 0, 0, NULL);
	lsdMachSetString(request, LSD_KEY_OP, LSD_OP_AX_CHECKIN);
	lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, MACH_PORT_NULL, 0, 0, NULL);
	lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, given, MACH_MSG_TYPE_MOVE_RECEIVE, 0, NULL);
	CHECK(find(getpid(), &found, &version) == noErr && found == second);

	// The registration goes with the port, not only with the process
	destroyPort(second);
	CHECK(waitFor(getpid(), false));

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
