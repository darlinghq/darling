// Copyright (C) 2026 Darling developers
//
// launchservicesd takes requests over plain Mach messages from any process (LSDMachProtocol.h). One with missing or
// wrong contents must not end it. A process that has checked in for Apple events is forgotten when launchservicesd ends,
// so the test checks in, sends such a request, and looks itself up again.
// This is Darling's own protocol. Runs on x86_64 and i386.
// Prints OK, or one line per failure with a non-zero exit status.

#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <stdio.h>
#include <unistd.h>
#include "../../src/frameworks/CoreServices/src/LaunchServices/LSDMach.c"

static int failures;
static mach_port_t eventPort;

static CFMutableDictionaryRef newRequest(const char *op)
{
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	if (op != NULL)
		lsdMachSetString(request, LSD_KEY_OP, op);
	return request;
}

// Sends the request (and releases it) and returns the error of the reply, or 1 without a reply
static int64_t call(CFDictionaryRef request, mach_port_t port, int64_t timeout)
{
	mach_port_t received = MACH_PORT_NULL;
	CFDictionaryRef reply = lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, port,
		MACH_MSG_TYPE_MAKE_SEND, timeout, &received);
	int64_t error = reply != NULL ? lsdMachGetInt64(reply, LSD_KEY_ERR) : 1;

	if (received != MACH_PORT_NULL)
		mach_port_deallocate(mach_task_self(), received);
	if (reply != NULL)
		CFRelease(reply);
	CFRelease(request);
	return error;
}

static Boolean checkIn(void)
{
	CFMutableDictionaryRef request = newRequest(LSD_OP_AE_CHECKIN);
	lsdMachSetInt64(request, LSD_KEY_PID, getpid());
	return call(request, eventPort, 30000) == 0;
}

static Boolean isKnown(void)
{
	CFMutableDictionaryRef request = newRequest(LSD_OP_AE_LOOKUP);
	lsdMachSetInt64(request, LSD_KEY_PID, getpid());
	return call(request, MACH_PORT_NULL, 30000) == 0;
}

// Takes over the request
static void try(const char *name, CFDictionaryRef request)
{
	call(request, MACH_PORT_NULL, 1000);
	if (isKnown())
		return;
	printf("FAIL: launchservicesd ended: %s\n", name);
	failures++;
	if (!checkIn())
		printf("FAIL: launchservicesd does not come back\n");
}

// A request with one value of a wrong type
static void tryValue(const char *op, const char *key, const char *type, CFTypeRef value)
{
	CFMutableDictionaryRef request = newRequest(op);
	CFStringRef string = CFStringCreateWithCString(NULL, key, kCFStringEncodingUTF8);
	char name[100];

	CFDictionarySetValue(request, string, value);
	CFRelease(string);
	snprintf(name, sizeof name, "%s, \"%s\" is %s", op != NULL ? op : "no operation", key, type);
	try(name, request);
}

int main(void)
{
	const UniChar half = 0xd800; // one half of a surrogate pair, which has no UTF-8 form
	CFStringRef noUTF8 = CFStringCreateWithCharacters(NULL, &half, 1);
	const int seven = 7;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &seven);
	CFDataRef data = CFDataCreate(NULL, (const UInt8 *)"abc", 3);
	CFDictionaryRef dictionary = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFArrayRef array = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	const struct { const char *type; CFTypeRef value; } values[] = {
		{ "a number", number }, { "a dictionary", dictionary }, { "an array", array }, { "data", data },
		{ "a boolean", kCFBooleanTrue }, { "a string", CFSTR("abc") }, { "a string without a UTF-8 form", noUTF8 },
	};
	// Each operation with the fields that are read for it
	const struct { const char *op; const char *keys[4]; } fields[] = {
		{ NULL, { LSD_KEY_OP } },
		{ LSD_OP_AE_CHECKIN, { LSD_KEY_PID, LSD_KEY_BUNDLE_ID, LSD_KEY_ENDPOINT } },
		{ LSD_OP_AE_LOOKUP, { LSD_KEY_PID, LSD_KEY_BUNDLE_ID, LSD_KEY_WAIT_MS } },
		{ LSD_OP_AE_QUEUE, { LSD_KEY_PID, LSD_KEY_EVENT, LSD_KEY_EVENT_ID } },
		{ LSD_OP_ASN_CHECKIN, { LSD_KEY_AUDIT_TOKEN } },
		{ LSD_OP_ASN_LOOKUP, { LSD_KEY_AUDIT_TOKEN } },
		{ LSD_OP_DESKTOP_SNAPSHOT },
		{ LSD_OP_REGISTER, { LSD_KEY_PATH } },
	};

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(200);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &eventPort);
	if (!checkIn() || !isKnown()) {
		printf("FAIL: launchservicesd does not answer\n");
		return 1;
	}

	try("an empty request", newRequest(NULL));
	try("an operation that does not exist", newRequest("no-such-operation"));
	try("an array instead of a dictionary", (CFDictionaryRef)CFRetain(array));
	for (int i = 0; i < sizeof fields / sizeof *fields; i++) {
		if (fields[i].op != NULL)
			try(fields[i].op, newRequest(fields[i].op));
		for (int k = 0; k < 4 && fields[i].keys[k] != NULL; k++)
			for (int v = 0; v < sizeof values / sizeof *values; v++)
				tryValue(fields[i].op, fields[i].keys[k], values[v].type, values[v].value);
	}
	CFMutableDictionaryRef request = newRequest(LSD_OP_AE_LOOKUP);
	CFDictionarySetValue(request, noUTF8, number);
	try("a key without a UTF-8 form", request);

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
