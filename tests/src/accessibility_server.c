// Copyright (C) 2026 Darling developers
//
// A process that answers accessibility requests (HIServices/AXServer.h, Darling's own), without AppKit.
// - Requests of another process arrive as Mach messages, which this test makes by hand. Every operation is answered.
// - A request that was given up has no effect later, whether the process has received it or not.
// - Requests are answered while the process runs its run loop to answer another one.
// - Hostile requests: messages that are damaged or too long, objects that do not exist, numbers that are not finite,
//   ranges that do not fit.
// - Requests of a process to itself with AXUIElement.h.
// Runs on x86_64 and i386. "accessibility_server <program>" has the messages answered by the other slice of this test.
// Prints OK, or one line per failure with a non-zero exit status.

#include "accessibility_server.h"

static mach_port_t port, replyPort;
static Buffer reply;

static mach_port_t newPort(void)
{
	mach_port_t new = MACH_PORT_NULL;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &new);
	return new;
}

static void destroyPort(mach_port_t old)
{
	mach_port_mod_refs(mach_task_self(), old, MACH_PORT_RIGHT_RECEIVE, -1);
}

static void sendRequest(mach_msg_header_t *request, mach_port_t replyTo)
{
	request->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	request->msgh_remote_port = port;
	request->msgh_local_port = replyTo;
	mach_msg(request, MACH_SEND_MSG | MACH_SEND_TIMEOUT, request->msgh_size, 0, 0, 5000, 0);
}

// The error in the reply. kRefused if the right for it is given back without one, kNothing if nothing comes in time.
enum { kRefused = 1, kNothing = 2 };
static int receiveReply(mach_port_t from, int milliseconds)
{
	memset(&reply, 0, sizeof reply);
	if (mach_msg(&reply.message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof reply, from, milliseconds, 0) !=
			MACH_MSG_SUCCESS)
		return kNothing;
	return reply.message.header.msgh_id == kAXMessageReply ? (int) CFSwapInt32LittleToHost(reply.message.code) : kRefused;
}

static int errorOf(mach_msg_header_t *request)
{
	sendRequest(request, replyPort);
	return receiveReply(replyPort, 5000);
}

static Boolean replyIs(const char *bytes, UInt32 length)
{
	return CFSwapInt32LittleToHost(reply.message.length) == length && memcmp(&reply.message + 1, bytes, length) == 0;
}

#define COUNT "s\5\0\0\0c\0o\0u\0n\0t\0"
#define COUNTER "s\7\0\0\0c\0o\0u\0n\0t\0e\0r\0"
#define ECHO "s\4\0\0\0e\0c\0h\0o\0"
#define STORED "s\6\0\0\0s\0t\0o\0r\0e\0d\0"
#define TOKEN "s\5\0\0\0t\0o\0k\0e\0n\0"
#define RANGE "v\4"
#define POSITION "v\1"
#define ZERO "\0\0\0\0\0\0\0\0"
#define ONE "\1\0\0\0\0\0\0\0"
#define MINUS_ONE "\xff\xff\xff\xff\xff\xff\xff\xff"

static void sendAction(const char *bytes, UInt32 length, mach_port_t replyTo)
{
	Buffer request;
	fill(&request, kAXMessageRequest, kAXOperationPerformAction, bytes, length);
	sendRequest(&request.message.header, replyTo);
}

static int64_t counterOf(void)
{
	Buffer request;
	int64_t result = -1;
	fill(&request, kAXMessageRequest, kAXOperationAttributeValue, VALUES(COUNTER "n"));
	if (errorOf(&request.message.header) == kAXErrorSuccess)
		memcpy(&result, (UInt8 *) (&reply.message + 1) + 1, sizeof result);
	return result;
}

static void testMessages(void)
{
	static const struct {
		const char *name;
		UInt32 operation;
		UInt32 token;
		const char *bytes; // the name and the argument
		UInt32 length;
		int error;
		const char *result;
		UInt32 resultLength;
	} requests[] = {
		{ "attribute names", kAXOperationAttributeNames, 0, VALUES("nn"), kAXErrorSuccess,
			VALUES("a\2\0\0\0s\6\0\0\0A\0X\0R\0o\0l\0e\0s\12\0\0\0A\0X\0C\0h\0i\0l\0d\0r\0e\0n\0") },
		{ "a value", kAXOperationAttributeValue, 0, VALUES(ECHO "n"), kAXErrorSuccess, VALUES(ECHO) },
		{ "the thread", kAXOperationAttributeValue, 0, VALUES("s\13\0\0\0m\0a\0i\0n\0 \0t\0h\0r\0e\0a\0d\0n"), kAXErrorSuccess,
			VALUES("t") },
		{ "an unknown attribute", kAXOperationAttributeValue, 0, VALUES(COUNT "n"), kAXErrorAttributeUnsupported, VALUES("") },
		{ "no value", kAXOperationAttributeValue, 0, VALUES(STORED "n"), kAXErrorNoValue, VALUES("") },
		{ "a value that cannot be sent", kAXOperationAttributeValue, 0, VALUES("s\3\0\0\0s\0e\0t\0n"), kAXErrorFailure,
			VALUES("") },
		{ "an object that does not exist", kAXOperationAttributeValue, 99, VALUES(ECHO "n"), kAXErrorInvalidUIElement,
			VALUES("") },
		{ "a count", kAXOperationAttributeValueCount, 0, VALUES("s\12\0\0\0A\0X\0C\0h\0i\0l\0d\0r\0e\0n\0n"), kAXErrorSuccess,
			VALUES("i\14\0\0\0\0\0\0\0") },
		{ "a range", kAXOperationAttributeValues, 0, VALUES(ECHO RANGE ONE ONE), kAXErrorSuccess,
			VALUES("a\2\0\0\0i" ONE "i" ONE) },
		{ "a range before the start", kAXOperationAttributeValues, 0, VALUES(ECHO RANGE MINUS_ONE ONE),
			kAXErrorIllegalArgument, VALUES("") },
		{ "a range of negative length", kAXOperationAttributeValues, 0, VALUES(ECHO RANGE ONE MINUS_ONE),
			kAXErrorIllegalArgument, VALUES("") },
		{ "several values", kAXOperationMultipleValues, 0, VALUES("na\2\0\0\0" TOKEN ECHO), kAXErrorSuccess,
			VALUES("a\2\0\0\0i" ZERO ECHO) },
		{ "whether it is settable", kAXOperationIsSettable, 0, VALUES(STORED "n"), kAXErrorSuccess, VALUES("t") },
		{ "setting a value", kAXOperationSetValue, 0, VALUES(STORED "f"), kAXErrorSuccess, VALUES("n") },
		{ "the value after that", kAXOperationAttributeValue, 0, VALUES(STORED "n"), kAXErrorSuccess, VALUES("f") },
		{ "parameterized names", kAXOperationParameterizedNames, 0, VALUES("nn"), kAXErrorSuccess,
			VALUES("a\2\0\0\0s\2\0\0\0p\0001\0s\2\0\0\0p\0002\0") },
		{ "a parameterized value", kAXOperationParameterizedValue, 0, VALUES(ECHO "t"), kAXErrorSuccess,
			VALUES("a\2\0\0\0" ECHO "t") },
		{ "action names", kAXOperationActionNames, 0, VALUES("nn"), kAXErrorSuccess,
			VALUES("a\2\0\0\0" COUNT "s\7\0\0\0r\0e\0s\0t\0a\0r\0t\0") },
		{ "a description", kAXOperationActionDescription, 0, VALUES(ECHO "n"), kAXErrorSuccess,
			VALUES("s\11\0\0\0d\0o\0e\0s\0 \0e\0c\0h\0o\0") },
		{ "an action", kAXOperationPerformAction, 0, VALUES(COUNT "n"), kAXErrorSuccess, VALUES("n") },
		{ "the counter after that", kAXOperationAttributeValue, 0, VALUES(COUNTER "n"), kAXErrorSuccess, VALUES("i" ONE) },
		{ "a position of NaN", kAXOperationElementAtPosition, 0, VALUES("n" POSITION "\0\0\0\0\0\0\xf8\x7f" ZERO),
			kAXErrorIllegalArgument, VALUES("") },
		{ "an infinite position", kAXOperationElementAtPosition, 0, VALUES("n" POSITION ZERO "\0\0\0\0\0\0\xf0\x7f"),
			kAXErrorIllegalArgument, VALUES("") },
		{ "a position of 1e300", kAXOperationElementAtPosition, 0, VALUES("n" POSITION "\x9c\x75\0\x88\x3c\xe4\x37\x7e" ZERO),
			kAXErrorIllegalArgument, VALUES("") },
	};
	Buffer request;

	for (int i = 0; i < sizeof requests / sizeof *requests; i++) {
		fill(&request, kAXMessageRequest, requests[i].operation, requests[i].bytes, requests[i].length);
		request.message.token[0] = CFSwapInt32HostToLittle(requests[i].token);
		const int error = errorOf(&request.message.header);
		CHECK(error == requests[i].error, "%s: %d", requests[i].name, error);
		// An answer with an error has no values
		CHECK(error != requests[i].error || replyIs(requests[i].result, requests[i].resultLength), "%s: another answer",
			requests[i].name);
	}
	fill(&request, kAXMessageRequest, kAXOperationElementAtPosition, VALUES("n" POSITION ZERO ZERO));
	CHECK(errorOf(&request.message.header) == kAXErrorSuccess && *(UInt8 *) (&reply.message + 1) == 'e', "a position");

	// Ranges that end after the largest integer. A 32-bit process cannot read the second one.
	fill(&request, kAXMessageRequest, kAXOperationAttributeValues, VALUES(ECHO RANGE ONE "\xff\xff\xff\x7f\0\0\0\0"));
	CHECK(errorOf(&request.message.header) == kAXErrorSuccess, "2^31 - 1 values from 1");
	fill(&request, kAXMessageRequest, kAXOperationAttributeValues, VALUES(ECHO RANGE ONE "\xff\xff\xff\xff\xff\xff\xff\x7f"));
	const int error = errorOf(&request.message.header);
	CHECK(error == kAXErrorSuccess || error == kRefused, "2^63 - 1 values from 1: %d", error);
}

static void testLongMessages(void)
{
	const UInt32 lengths[] = { kAXCodecMaxLength, kAXCodecMaxLength + 4, 40 << 20 };
	int errors[3];
	for (int i = 0; i < 3; i++) {
		AXMessage *message = createLong(kAXMessageRequest, kAXOperationSetValue, VALUES(STORED), lengths[i]);
		errors[i] = errorOf(&message->header);
		CHECK(errors[i] == (i == 0 ? kAXErrorSuccess : kRefused), "a request of %u bytes: %d", (unsigned) lengths[i],
			errors[i]);
		free(message);
	}
}

static void testDamagedMessages(void)
{
	static const TestMessage requests[] = {
		{ "no values", VALUES(""), kGood },
		{ "one value", VALUES("n"), kGood },
		{ "three values", VALUES("nnn"), kGood },
		{ "a damaged value", VALUES("na\xff\xff\xff\xff"), kGood },
		{ "another message ID", VALUES(ECHO "n"), kOtherID },
		{ "another version", VALUES("nn"), kOtherVersion },
		{ "a length beyond the end", VALUES("nn"), kLongerThanItIs },
		{ "half a message", VALUES("nn"), kShortMessage },
	};
	Buffer request;
	for (UInt32 operation = 0; operation < 20; operation++) {
		for (int i = 0; i < sizeof requests / sizeof *requests; i++) {
			const TestMessage *damaged = &requests[i];
			fill(&request, damaged->kind == kOtherID ? 1 : kAXMessageRequest, operation, damaged->bytes, damaged->length);
			if (damaged->kind == kOtherVersion)
				request.message.version = 0;
			else if (damaged->kind == kLongerThanItIs)
				request.message.length = CFSwapInt32HostToLittle(0xfffffff0);
			else if (damaged->kind == kShortMessage)
				request.message.header.msgh_size = sizeof(mach_msg_header_t) + 8;
			const int error = errorOf(&request.message.header);
			CHECK(error == kRefused, "a request with %s: %d", damaged->name, error);
			if (failures > 10)
				return;
		}
		// Good messages for operations and with arguments that do not exist
		fill(&request, kAXMessageRequest, operation, VALUES("tt"));
		const int error = errorOf(&request.message.header);
		CHECK(error != kRefused && error != kNothing, "operation %u with other arguments: %d", (unsigned) operation, error);
	}

	// Memory outside of the message
	struct { mach_msg_header_t header; mach_msg_body_t body; mach_msg_ool_descriptor_t memory; } outside =
		{ { MACH_MSGH_BITS_COMPLEX }, { 1 } };
	outside.header.msgh_id = kAXMessageRequest;
	outside.header.msgh_size = sizeof outside;
	outside.memory.address = &reply;
	outside.memory.size = sizeof reply;
	outside.memory.copy = MACH_MSG_VIRTUAL_COPY;
	outside.memory.type = MACH_MSG_OOL_DESCRIPTOR;
	outside.header.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	outside.header.msgh_remote_port = port;
	outside.header.msgh_local_port = replyPort;
	mach_msg(&outside.header, MACH_SEND_MSG, sizeof outside, 0, 0, 0, 0);
	int error = receiveReply(replyPort, 5000);
	CHECK(error == kRefused, "a request with memory outside of the message: %d", error);

	// Without a right for the reply
	fill(&request, kAXMessageRequest, kAXOperationPerformAction, VALUES(COUNT "n"));
	request.message.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	request.message.header.msgh_remote_port = port;
	const int64_t before = counterOf();
	mach_msg(&request.message.header, MACH_SEND_MSG, request.message.header.msgh_size, 0, 0, 0, 0);
	CHECK(before > 0 && counterOf() == before, "a request without a right for the reply had an effect");
}

// The client has destroyed its port when the process comes to the request
static void testGivenUp(pid_t pid)
{
	const int64_t before = counterOf();
	mach_port_t other = newPort();

	kill(pid, SIGSTOP);
	waitpid(pid, NULL, WUNTRACED);
	sendAction(VALUES(COUNT "n"), other);
	destroyPort(other);
	kill(pid, SIGCONT);
	CHECK(before > 0 && counterOf() == before, "a request to a stopped process had an effect later");

	// The process receives this one while its main thread is busy
	other = newPort();
	sendAction(VALUES("s\5\0\0\0s\0l\0e\0e\0p\0n"), replyPort);
	usleep(100000);
	sendAction(VALUES(COUNT "n"), other);
	usleep(100000);
	destroyPort(other);
	CHECK(receiveReply(replyPort, 5000) == kAXErrorSuccess, "a request that takes long");
	CHECK(counterOf() == before, "a request to a busy process had an effect later");
}

static void testRunLoop(void)
{
	Buffer request;
	const mach_port_t other = newPort();
	sendAction(VALUES("s\10\0\0\0r\0u\0n\0 \0l\0o\0o\0p\0n"), other);
	usleep(100000);
	fill(&request, kAXMessageRequest, kAXOperationAttributeValue, VALUES(ECHO "n"));
	sendRequest(&request.message.header, replyPort);
	CHECK(receiveReply(replyPort, 1000) == kAXErrorSuccess, "no answer while an action runs the run loop");
	CHECK(receiveReply(other, 5000) == kAXErrorSuccess, "an action that runs the run loop");
	destroyPort(other);
}

static void *requestOwn(void *info)
{
	CFTypeRef value = NULL;
	const AXError error = AXUIElementCopyAttributeValue(info, CFSTR("main thread"), &value);
	CHECK(error == kAXErrorSuccess && value == kCFBooleanFalse, "the own process on another thread: error %d", (int) error);
	return NULL;
}

static void testOwnProcess(void)
{
	AXUIElementRef application = AXUIElementCreateApplication(getpid());
	AXServerToken token = 1;
	pthread_t thread;

	CHECK(valueError(application, CFSTR("token")) == kAXErrorNotImplemented, "the own process without accessibility");
	CHECK(AXServerStart(NULL) == kAXErrorIllegalArgument && AXServerStart(&callbacks) == kAXErrorSuccess &&
		AXServerStart(&callbacks) == kAXErrorIllegalArgument, "AXServerStart");
	AXUIElementRef child = copyChild(application), foreign = AXUIElementCreateApplication(1);
	CHECK(child != NULL && integer(child, CFSTR("token")) == kChild, "a child in the own process");
	CHECK(AXServerGetToken(application, &token) && token == 0, "the token of the application");
	CHECK(AXServerGetToken(child, &token) && token == kChild, "the token of the child");
	CHECK(!AXServerGetToken(foreign, &token), "a token of another process");
	CHECK(valueError(application, CFSTR("unknown")) == kAXErrorAttributeUnsupported, "an unknown attribute");
	testRequests(getpid());
	pthread_create(&thread, NULL, requestOwn, (void *) application);
	pthread_join(thread, NULL);
}

int main(int argc, char **argv)
{
	uint32_t size = sizeof ownPath;
	UInt32 version;
	_NSGetExecutablePath(ownPath, &size);
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(100);
	if (argc > 1 && strcmp(argv[1], "server") == 0)
		return serve();

	pipe(readyPipe);
	const pid_t pid = start(argc > 1 ? argv[1] : ownPath, "server", NULL);
	replyPort = newPort();
	if (_LSCopyAccessibilityPort(pid, 10, &port, &version) == noErr) {
		testMessages();
		testLongMessages();
		testDamagedMessages();
		testGivenUp(pid);
		testRunLoop();
	} else {
		CHECK(false, "no port");
	}
	end(pid);
	testOwnProcess();
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
