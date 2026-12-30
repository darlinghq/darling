// Copyright (C) 2026 Darling developers
//
// Accessibility requests to other processes (AXUIElement.h). The processes that answer are this program too, with the
// functions of accessibility_server.h, so this needs no AppKit.
// - Every request and its answer arrive, with values that cannot be sent and values of other processes refused.
// - A process that is stopped, ends, was replaced or never answered requests gives the documented error in time, and a
//   request that was given up has no effect later.
// - A port is not used again when no valid reply came from it.
// - Damaged replies, and a reply from another process than the one asked, are refused.
// Runs on x86_64 and i386. "accessibility_requests <program>" has the requests answered by the other slice of this test.
// Prints OK, or one line per failure with a non-zero exit status.

#include "accessibility_server.h"

// --- Processes that answer wrongly ---

static const TestMessage valueReplies[] = {
	{ "a good reply", VALUES("t"), kGood },
	{ "another message ID", VALUES("t"), kOtherID },
	{ "another version", VALUES("t"), kOtherVersion },
	{ "a length beyond the end", VALUES("t"), kLongerThanItIs },
	{ "a length that leaves something over", VALUES("tnnnnnnn"), kShorterThanItIs },
	{ "a port right", VALUES("t"), kWithRight },
	{ "no reply", VALUES("t"), kDestroyed },
	{ "an error that does not exist", VALUES("t"), kError5 },
	{ "half a message", VALUES("t"), kShortMessage },
	{ "no value", VALUES(""), kGood },
	{ "two values", VALUES("tt"), kGood },
	{ "a damaged value", VALUES("s\xff\xff\xff\xff"), kGood },
	{ "a message that is too long", VALUES("t"), kTooLong },
};
static const TestMessage otherReplies[] = {
	{ "names that are not strings", VALUES("a\1\0\0\0t"), kGood },
	{ "a negative count", VALUES("i\xff\xff\xff\xff\xff\xff\xff\xff"), kGood },
	{ "too few values", VALUES("a\1\0\0\0t"), kGood },
	{ "a number for a boolean", VALUES("i\1\0\0\0\0\0\0\0"), kGood },
	{ "a result of an action", VALUES("t"), kGood },
	{ "a string for an element", VALUES("s\0\0\0\0"), kGood },
	{ "a number for a description", VALUES("i\1\0\0\0\0\0\0\0"), kGood },
	{ "a string for values", VALUES("s\0\0\0\0"), kGood },
};
enum { kValueReplies = sizeof valueReplies / sizeof *valueReplies, kOtherReplies = sizeof otherReplies / sizeof *otherReplies };

static mach_port_t checkedInPort(void)
{
	mach_port_t port;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
	_LSCheckInAccessibilityPort(port);
	return port;
}

// Answers one request after the other with the replies above
static int serveDamaged(void)
{
	const mach_port_t port = checkedInPort();
	ready();
	for (int i = 0;; i++) {
		Buffer in, out;
		if (mach_msg(&in.message.header, MACH_RCV_MSG, 0, sizeof in, port, 0, 0) != MACH_MSG_SUCCESS)
			return 1;
		const TestMessage *reply = i < kValueReplies ? &valueReplies[i] : &otherReplies[(i - kValueReplies) % kOtherReplies];
		if (reply->kind == kDestroyed) {
			mach_msg_destroy(&in.message.header);
			continue;
		}
		fill(&out, reply->kind == kOtherID ? kAXMessageRequest : kAXMessageReply, 0, reply->bytes, reply->length);
		mach_msg_header_t *header = &out.message.header;
		header->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
		header->msgh_remote_port = in.message.header.msgh_remote_port;
		if (reply->kind == kOtherVersion)
			out.message.version = CFSwapInt32HostToLittle(kAXMessageVersion + 1);
		else if (reply->kind == kLongerThanItIs)
			out.message.length = CFSwapInt32HostToLittle(100);
		else if (reply->kind == kShorterThanItIs)
			out.message.length = CFSwapInt32HostToLittle(1);
		else if (reply->kind == kError5)
			out.message.code = CFSwapInt32HostToLittle(5);
		else if (reply->kind == kShortMessage)
			header->msgh_size = sizeof *header + 4;
		else if (reply->kind == kWithRight) {
			struct { mach_msg_header_t header; mach_msg_body_t body; mach_msg_port_descriptor_t port; UInt8 rest[40]; } right =
				{ *header, { 1 }, { port, 0, 0, MACH_MSG_TYPE_MAKE_SEND, MACH_MSG_PORT_DESCRIPTOR } };
			right.header.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
			right.header.msgh_size = sizeof right;
			mach_msg(&right.header, MACH_SEND_MSG, sizeof right, 0, 0, 0, 0);
			continue;
		} else if (reply->kind == kTooLong) {
			AXMessage *message = createLong(kAXMessageReply, 0, "", 0, kAXCodecMaxLength + 4);
			message->header.msgh_bits = header->msgh_bits;
			message->header.msgh_remote_port = header->msgh_remote_port;
			mach_msg(&message->header, MACH_SEND_MSG, message->header.msgh_size, 0, 0, 0, 0);
			free(message);
			continue;
		}
		mach_msg(header, MACH_SEND_MSG, header->msgh_size, 0, 0, 0, 0);
	}
}

// Does not answer the first request, and has another port from then on. The first one stays open.
static int serveMoved(void)
{
	const mach_port_t port = checkedInPort();
	Buffer in;
	ready();
	if (mach_msg(&in.message.header, MACH_RCV_MSG, 0, sizeof in, port, 0, 0) != MACH_MSG_SUCCESS)
		return 1;
	mach_msg_destroy(&in.message.header);
	return serve();
}

// Passes each request on to another process, with the right for the reply
static int serveRelay(pid_t to)
{
	const mach_port_t port = checkedInPort();
	mach_port_t other;
	UInt32 version;
	if (_LSCopyAccessibilityPort(to, 10, &other, &version) != noErr)
		return 1;
	ready();
	for (;;) {
		Buffer in;
		if (mach_msg(&in.message.header, MACH_RCV_MSG, 0, sizeof in, port, 0, 0) != MACH_MSG_SUCCESS)
			return 1;
		in.message.header.msgh_local_port = in.message.header.msgh_remote_port;
		in.message.header.msgh_remote_port = other;
		in.message.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MOVE_SEND_ONCE);
		mach_msg(&in.message.header, MACH_SEND_MSG, in.message.header.msgh_size, 0, 0, 0, 0);
	}
}

// --- The client ---

static void testValues(pid_t pid)
{
	AXUIElementRef application = AXUIElementCreateApplication(pid);
	CFTypeRef value = NULL;
	AXError error;

	error = AXUIElementCopyAttributeValue(application, CFSTR("main thread"), &value);
	CHECK(error == kAXErrorSuccess && value == kCFBooleanTrue, "not answered on the main thread: error %d", (int) error);
	CHECK(valueError(application, CFSTR("set")) == kAXErrorFailure, "a value that cannot be sent");
	CHECK(valueError(application, CFSTR("foreign")) == kAXErrorFailure, "an element of a third process");
	CHECK(valueError(application, CFSTR("too large")) == kAXErrorFailure, "a value that is too large");

	// Values that this process cannot send
	CFSetRef set = CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks);
	AXUIElementRef other = AXUIElementCreateApplication(getpid());
	CHECK(AXUIElementSetAttributeValue(application, CFSTR("stored"), set) == kAXErrorIllegalArgument, "a set is sent");
	CHECK(AXUIElementSetAttributeValue(application, CFSTR("stored"), other) == kAXErrorInvalidUIElement,
		"an element of this process is sent");
	CFRelease(set);
	CFRelease(other);

	// The error is in the place of the value
	CFArrayRef names = strings(CFSTR("set"), CFSTR("echo")), array = NULL;
	AXError unsent = 0;
	error = AXUIElementCopyMultipleAttributeValues(application, names, 0, &array);
	CHECK(error == kAXErrorSuccess && AXValueGetValue(CFArrayGetValueAtIndex(array, 0), kAXValueTypeAXError, &unsent) &&
		unsent == kAXErrorFailure && CFEqual(CFArrayGetValueAtIndex(array, 1), CFSTR("echo")),
		"a value that cannot be sent among several: error %d, %d", (int) error, (int) unsent);
	CFRelease(names);
	CFRelease(application);
}

static double timeOf(AXUIElementRef element, CFStringRef attribute, AXError expected, const char *name)
{
	const CFAbsoluteTime begin = CFAbsoluteTimeGetCurrent();
	const AXError error = valueError(element, attribute);
	CHECK(error == expected, "%s: error %d", name, (int) error);
	return CFAbsoluteTimeGetCurrent() - begin;
}

static unsigned portNames(void)
{
	mach_port_name_array_t names;
	mach_port_type_array_t types;
	mach_msg_type_number_t count = 0, typeCount = 0;
	mach_port_names(mach_task_self(), &names, &count, &types, &typeCount);
	vm_deallocate(mach_task_self(), (vm_address_t) names, count * sizeof *names);
	vm_deallocate(mach_task_self(), (vm_address_t) types, typeCount * sizeof *types);
	return count;
}

static void testStopped(pid_t pid)
{
	AXUIElementRef application = AXUIElementCreateApplication(pid), systemWide = AXUIElementCreateSystemWide();
	const int64_t before = integer(application, CFSTR("counter"));
	double time;

	portNames();
	const unsigned names = portNames();
	kill(pid, SIGSTOP);
	time = timeOf(application, CFSTR("token"), kAXErrorCannotComplete, "a stopped process");
	CHECK(time > 1.4 && time < 2.2, "a stopped process: %.2f s", time);
	AXUIElementSetMessagingTimeout(systemWide, 0.6);
	time = timeOf(application, CFSTR("token"), kAXErrorCannotComplete, "a stopped process, global timeout");
	CHECK(time > 0.5 && time < 1.3, "a stopped process, global timeout: %.2f s", time);
	AXUIElementSetMessagingTimeout(application, 0.1);
	time = timeOf(application, CFSTR("token"), kAXErrorCannotComplete, "a stopped process, timeout of the element");
	CHECK(time > 0.05 && time < 0.5, "a stopped process, timeout of the element: %.2f s", time);
	AXUIElementSetMessagingTimeout(systemWide, 0);
	// More than the port's queue holds, so that some fail in the reply and some already when they are sent
	for (int i = 0; i < 12; i++) {
		const AXError error = AXUIElementPerformAction(application, CFSTR("count"));
		CHECK(error == kAXErrorCannotComplete, "an action of a stopped process: error %d", (int) error);
	}
	CHECK(portNames() <= names, "%u port names before the requests, %u after them", names, portNames());
	kill(pid, SIGCONT);
	AXUIElementSetMessagingTimeout(application, 5);
	CHECK(integer(application, CFSTR("counter")) == before, "requests that were given up had an effect: %d of them",
		(int) (integer(application, CFSTR("counter")) - before));
	CHECK(AXUIElementPerformAction(application, CFSTR("count")) == kAXErrorSuccess &&
		integer(application, CFSTR("counter")) == before + 1, "an action after that");
	CFRelease(application);
}

static void testEnd(const char *program)
{
	double time;
	pid_t pid = start(program, "server", NULL);
	AXUIElementRef application = AXUIElementCreateApplication(pid), child = copyChild(application);
	AXUIElementSetMessagingTimeout(application, 10);

	// Another program with the same process ID: the application is the new one, its object is gone
	CHECK(AXUIElementPerformAction(application, CFSTR("restart")) == kAXErrorSuccess, "restart");
	waitUntilReady();
	CHECK(integer(application, CFSTR("token")) == 0, "a process that was replaced does not answer");
	CHECK(child != NULL && valueError(child, CFSTR("token")) == kAXErrorInvalidUIElement,
		"an object of the replaced process is not invalid");

	time = timeOf(application, CFSTR("exit"), kAXErrorCannotComplete, "a process that ends");
	CHECK(time < 3, "a process that ends is waited for: %.2f s", time);
	waitpid(pid, NULL, 0);
	time = timeOf(application, CFSTR("token"), kAXErrorCannotComplete, "a process that has ended");
	CHECK(time < 3, "a process that has ended: %.2f s", time);

	AXUIElementRef launchd = AXUIElementCreateApplication(1);
	time = timeOf(launchd, CFSTR("token"), kAXErrorCannotComplete, "a process without accessibility");
	CHECK(time < 1, "a process without accessibility: %.2f s", time);
}

static void testMoved(void)
{
	const pid_t pid = start(ownPath, "moved", NULL);
	AXUIElementRef application = AXUIElementCreateApplication(pid);
	AXUIElementSetMessagingTimeout(application, 5);
	timeOf(application, CFSTR("token"), kAXErrorCannotComplete, "a request that is dropped");
	waitUntilReady();
	CHECK(integer(application, CFSTR("token")) == 0, "a process that has a new port does not answer");
	end(pid);
}

static void testDamagedReplies(void)
{
	const pid_t pid = start(ownPath, "damaged", NULL);
	AXUIElementRef application = AXUIElementCreateApplication(pid), element = NULL;
	CFArrayRef array = NULL;
	CFStringRef string = NULL;
	CFIndex count = 0;
	Boolean settable;

	AXUIElementSetMessagingTimeout(application, 10);
	for (int i = 0; i < kValueReplies; i++) {
		const double time = timeOf(application, CFSTR("value"), i == 0 ? kAXErrorSuccess : kAXErrorCannotComplete,
			valueReplies[i].name);
		CHECK(time < 3, "%s: %.2f s", valueReplies[i].name, time);
	}
	CFArrayRef names = strings(CFSTR("a"), CFSTR("b"));
	const AXError errors[kOtherReplies] = {
		AXUIElementCopyAttributeNames(application, &array),
		AXUIElementGetAttributeValueCount(application, CFSTR("a"), &count),
		AXUIElementCopyMultipleAttributeValues(application, names, 0, &array),
		AXUIElementIsAttributeSettable(application, CFSTR("a"), &settable),
		AXUIElementPerformAction(application, CFSTR("a")),
		AXUIElementCopyElementAtPosition(application, 0, 0, &element),
		AXUIElementCopyActionDescription(application, CFSTR("a"), &string),
		AXUIElementCopyAttributeValues(application, CFSTR("a"), 0, 1, &array),
	};
	for (int i = 0; i < kOtherReplies; i++)
		CHECK(errors[i] == kAXErrorCannotComplete, "%s: error %d", otherReplies[i].name, (int) errors[i]);
	end(pid);
}

static void testRelay(pid_t server)
{
	char argument[20];
	snprintf(argument, sizeof argument, "%d", (int) server);
	const pid_t pid = start(ownPath, "relay", argument);
	AXUIElementRef application = AXUIElementCreateApplication(pid);
	AXUIElementSetMessagingTimeout(application, 5);
	const double time = timeOf(application, CFSTR("token"), kAXErrorCannotComplete, "a reply of a third process");
	CHECK(time < 3, "a reply of a third process: %.2f s", time);
	end(pid);
}

static pid_t sharedServer;

static void *requestMany(void *info)
{
	AXUIElementRef application = AXUIElementCreateApplication(sharedServer);
	AXUIElementSetMessagingTimeout(application, 20);
	for (int i = 0; i < 100; i++) {
		CFStringRef name = CFStringCreateWithFormat(NULL, NULL, CFSTR("echo %d %d"), (int) (intptr_t) info, i);
		CFTypeRef value = NULL;
		const AXError error = AXUIElementCopyAttributeValue(application, name, &value);
		CHECK(error == kAXErrorSuccess && CFEqual(value, name), "a request among many: error %d", (int) error);
		if (error == kAXErrorSuccess)
			CFRelease(value);
		CFRelease(name);
	}
	CFRelease(application);
	return NULL;
}

static void testThreads(pid_t pid)
{
	pthread_t threads[8];
	sharedServer = pid;
	for (int i = 0; i < 8; i++)
		pthread_create(&threads[i], NULL, requestMany, (void *) (intptr_t) i);
	for (int i = 0; i < 8; i++)
		pthread_join(threads[i], NULL);
}

int main(int argc, char **argv)
{
	uint32_t size = sizeof ownPath;
	_NSGetExecutablePath(ownPath, &size);
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(100);
	if (argc > 1 && strcmp(argv[1], "server") == 0)
		return serve();
	if (argc > 1 && strcmp(argv[1], "damaged") == 0)
		return serveDamaged();
	if (argc > 1 && strcmp(argv[1], "moved") == 0)
		return serveMoved();
	if (argc > 2 && strcmp(argv[1], "relay") == 0)
		return serveRelay(atoi(argv[2]));

	const char *program = argc > 1 ? argv[1] : ownPath;
	pipe(readyPipe);
	const pid_t server = start(program, "server", NULL);
	testRequests(server);
	if (failures) {
		// The rest needs these requests
		end(server);
		return 1;
	}
	testValues(server);
	testThreads(server);
	testStopped(server);
	testRelay(server);
	end(server);
	testEnd(program);
	testMoved();
	testDamagedReplies();
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
