/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Apple events between a ppc process and an x86_64 one, through launchservicesd (the ppc side uses its Mach
 * transport, the x86_64 side XPC). Built by build.sh in this directory; run it in the guest:
 * `darling shell <output>/ppc_ae <output>/ae_peer` prints a line for each check and "PASS".
 *
 * The program starts ae_peer (x86_64), which installs a handler for 'TEST'/'ECHO' and 'TEST'/'NORE'. It
 * sends ECHO and waits for the reply, an event nobody handles, and NORE without a reply. Between the two byte
 * orders, data of the types the Apple Event Manager defines is flipped, and data of an application's own type with
 * the flipper the receiver installed (CoreEndianInstallFlipper). ae_peer then sends
 * 'TEST'/'BACK' to this process and checks its reply; it exits with 0 when BACK was answered and NORE came.
 */

#if defined(__ppc__)
#include <AE/AE.h> // the headers of the tree
#include <CoreFoundation/CoreFoundation.h>
#else
#include <CoreServices/CoreServices.h> // the SDK's
#endif
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static int backReceived;
static char backText[256];

static void copyText(const AppleEvent* event, char* buffer, size_t size)
{
	DescType type;
	Size actual = 0;
	buffer[0] = 0;
	if (AEGetParamPtr(event, keyDirectObject, typeUTF8Text, &type, buffer, size - 1, &actual) == noErr)
		buffer[actual < (Size) size ? actual : (Size) size - 1] = 0;
}

static OSErr backHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	char answer[300];
	copyText(event, backText, sizeof(backText));
	snprintf(answer, sizeof(answer), "back: %s", backText);
	AEPutParamPtr(reply, keyDirectObject, typeUTF8Text, answer, strlen(answer));
	backReceived++;
	return noErr;
}

static OSStatus sendTo(pid_t pid, AEEventID eventID, const char* text, AESendMode mode, AppleEvent* reply)
{
	AEAddressDesc target;
	AppleEvent event;
	SInt32 value = pid;
	OSStatus status = AECreateDesc(typeKernelProcessID, &value, sizeof(value), &target);
	if (status != noErr)
		return status;
	status = AECreateAppleEvent('TEST', eventID, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	if (status != noErr)
		return status;
	if (text != NULL)
		AEPutParamPtr(&event, keyDirectObject, typeUTF8Text, text, strlen(text));
	UInt32 cust[2] = { 1, 2 };
	AEPutParamPtr(&event, 'cust', 'Cust', cust, sizeof(cust));
	status = AESendMessage(&event, reply, mode, 30 * 60);
	AEDisposeDesc(&event);
	return status;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 2) {
		fprintf(stderr, "usage: %s <ae_peer>\n", argv[0]);
		return 2;
	}

	OSErr err = AEInstallEventHandler('TEST', 'BACK', NewAEEventHandlerUPP(backHandler), 0, false);
	CHECK(err == noErr, "AEInstallEventHandler('TEST', 'BACK'): %d", (int) err);

	pid_t peer = 0;
	char* peerArgs[] = { argv[1], NULL };
	int spawned = posix_spawn(&peer, argv[1], NULL, NULL, peerArgs, environ);
	CHECK(spawned == 0 && peer > 0, "posix_spawn(ae_peer): %d, pid %d", spawned, (int) peer);
	if (spawned != 0)
		return 1;

	// The lookup waits for the new process to check in.
	AppleEvent reply;
	char text[256];
	OSStatus status = sendTo(peer, 'ECHO', "hello", kAEWaitReply, &reply);
	copyText(&reply, text, sizeof(text));
	CHECK(status == noErr && strcmp(text, "echo: hello") == 0, "ECHO to x86_64 with kAEWaitReply: %d, reply \"%s\"",
	      (int) status, text);
	DescType type;
	Size size = 0;
	SInt32 number = 0, sum = 0;
	double real = 0;
	UniChar unicode[2] = { 0, 0 };
	AEGetParamPtr(&reply, 'numb', typeSInt32, &type, &number, sizeof(number), &size);
	CHECK(number == 0x01020304, "typeSInt32 from x86_64: 0x%08x", (unsigned) number);
	AEGetParamPtr(&reply, 'real', typeIEEE64BitFloatingPoint, &type, &real, sizeof(real), &size);
	CHECK(real == 2.5, "typeIEEE64BitFloatingPoint from x86_64: %g", real);
	AEGetParamPtr(&reply, 'utxt', typeUnicodeText, &type, unicode, sizeof(unicode), &size);
	CHECK(size == 4 && unicode[0] == 'h' && unicode[1] == 0xe9, "typeUnicodeText from x86_64: %04x %04x", unicode[0],
	      unicode[1]);
	AEGetParamPtr(&reply, 'sum ', typeSInt32, &type, &sum, sizeof(sum), &size);
	CHECK(sum == 12, "an own type, flipped by the receiver's flipper: %d", (int) sum);
	AEDisposeDesc(&reply);

	status = sendTo(peer, 'NONE', NULL, kAEWaitReply, &reply);
	CHECK(status == errAEEventNotHandled, "an event without a handler: %d (errAEEventNotHandled)", (int) status);
	AEDisposeDesc(&reply);

	status = sendTo(peer, 'NORE', "no reply", kAENoReply, NULL);
	CHECK(status == noErr, "NORE with kAENoReply: %d", (int) status);

	// ae_peer sends BACK once it has answered ECHO; it arrives on the main run loop.
	for (int i = 0; i < 300 && !backReceived; i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, true);
	CHECK(backReceived == 1 && strcmp(backText, "from x86_64") == 0,
	      "BACK from x86_64 handled on the main run loop: %d, \"%s\"", backReceived, backText);

	int waitStatus = 0;
	pid_t done = waitpid(peer, &waitStatus, 0);
	CHECK(done == peer && WIFEXITED(waitStatus) && WEXITSTATUS(waitStatus) == 0,
	      "ae_peer: our reply to BACK was right, NORE arrived (exit %d)", WIFEXITED(waitStatus) ? WEXITSTATUS(waitStatus) : -1);

	status = sendTo(peer, 'ECHO', "gone", kAEWaitReply, &reply);
	CHECK(status == procNotFound, "ECHO to the exited process: %d (procNotFound)", (int) status);
	AEDisposeDesc(&reply);

	if (failures == 0)
		printf("PASS\n");
	else
		printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
