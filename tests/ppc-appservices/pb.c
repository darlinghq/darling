/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The Pasteboard Manager (HIServices, Pasteboard.h) between two processes, which can be of different architectures
 * (ppc and x86_64, through the pboard service):
 * - the first process puts a flavor with data and a promised flavor on a pasteboard of its own name, then starts the
 *   peer (<peer> peer <name>);
 * - the peer reads both (the promise is kept by the first process's promise keeper), then clears the pasteboard and
 *   puts its own flavor and promise, says "ready" on its standard output and waits;
 * - the first process reads them (the peer's keeper keeps the promise) and lets the peer end.
 *
 *   pb <peer program>
 *
 * Built for ppc as ppc_pb and for x86_64 as x86_64_pb. Prints a line for each check (the peer's prefixed with
 * "peer") and a PASS line at the end. Contract: Pasteboard Manager Reference.
 */
#if defined(__ppc__)
#include <HIServices/Pasteboard.h> // the headers of the tree
#include <CoreFoundation/CoreFoundation.h>
#else
#include <ApplicationServices/ApplicationServices.h> // the SDK's
#endif
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#define FLAVOR_TEXT CFSTR("public.utf8-plain-text")
#define FLAVOR_PROMISED CFSTR("org.darlinghq.test.promised")

static int g_failures;
static const char* g_who = "";

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s%s: ", g_who, ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

static CFDataRef createData(const char* text)
{
	return CFDataCreate(NULL, (const UInt8*) text, (CFIndex) strlen(text));
}

static Boolean dataIs(CFDataRef data, const char* text)
{
	return data != NULL && CFDataGetLength(data) == (CFIndex) strlen(text) && memcmp(CFDataGetBytePtr(data), text, strlen(text)) == 0;
}

static int g_kept;

static OSStatus keepPromise(PasteboardRef pasteboard, PasteboardItemID item, CFStringRef flavor, void* context)
{
	CFDataRef data = createData((const char*) context);
	OSStatus status = PasteboardPutItemFlavor(pasteboard, item, flavor, data, kPasteboardFlavorNoFlags);
	CFRelease(data);
	g_kept++;
	return status;
}

// Puts a flavor with data and a promised one on the pasteboard, as its new owner
static void writeBoard(PasteboardRef pasteboard, const char* text, const char* promised)
{
	OSStatus status = PasteboardClear(pasteboard);
	expect(status == noErr, "PasteboardClear: %d", (int) status);
	status = PasteboardSetPromiseKeeper(pasteboard, keepPromise, (void*) promised);
	expect(status == noErr, "PasteboardSetPromiseKeeper: %d", (int) status);
	CFDataRef data = createData(text);
	status = PasteboardPutItemFlavor(pasteboard, (PasteboardItemID) 1, FLAVOR_TEXT, data, kPasteboardFlavorNoFlags);
	CFRelease(data);
	expect(status == noErr, "PasteboardPutItemFlavor(data): %d", (int) status);
	status = PasteboardPutItemFlavor(pasteboard, (PasteboardItemID) 1, FLAVOR_PROMISED, kPasteboardPromisedData, kPasteboardFlavorNoFlags);
	expect(status == noErr, "PasteboardPutItemFlavor(promise): %d", (int) status);
}

// Reads what the other process put
static void readBoard(PasteboardRef pasteboard, const char* text, const char* promised)
{
	PasteboardSyncFlags flags = PasteboardSynchronize(pasteboard);
	expect((flags & kPasteboardClientIsOwner) == 0, "the other process owns the pasteboard (flags %#x)", (unsigned) flags);
	ItemCount count = 0;
	OSStatus status = PasteboardGetItemCount(pasteboard, &count);
	expect(status == noErr && count == 1, "PasteboardGetItemCount: %d, %d", (int) status, (int) count);
	PasteboardItemID item = 0;
	status = PasteboardGetItemIdentifier(pasteboard, 1, &item);
	expect(status == noErr, "PasteboardGetItemIdentifier: %d", (int) status);
	CFDataRef data = NULL;
	status = PasteboardCopyItemFlavorData(pasteboard, item, FLAVOR_TEXT, &data);
	expect(status == noErr && dataIs(data, text), "the data flavor is \"%s\": %d", text, (int) status);
	if (data != NULL)
		CFRelease(data);
	data = NULL;
	status = PasteboardCopyItemFlavorData(pasteboard, item, FLAVOR_PROMISED, &data);
	expect(status == noErr && dataIs(data, promised), "the promised flavor is kept by the owner: \"%s\": %d", promised, (int) status);
	if (data != NULL)
		CFRelease(data);
}

static int peer(const char* name)
{
	g_who = "peer ";
	CFStringRef cfName = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
	PasteboardRef pasteboard = NULL;
	OSStatus status = PasteboardCreate(cfName, &pasteboard);
	expect(status == noErr && pasteboard != NULL, "PasteboardCreate: %d", (int) status);
	if (pasteboard == NULL)
		return 1;
	readBoard(pasteboard, "from the first", "promised by the first");
	writeBoard(pasteboard, "from the peer", "promised by the peer");
	printf("ready\n");
	fflush(stdout);
	// until the first process is done (it closes the pipe)
	char c;
	while (read(STDIN_FILENO, &c, 1) > 0)
		;
	expect(g_kept == 1, "the peer kept its promise once (%d)", g_kept);
	CFRelease(pasteboard);
	CFRelease(cfName);
	return g_failures ? 1 : 0;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc == 3 && strcmp(argv[1], "peer") == 0)
		return peer(argv[2]);
	if (argc != 2) {
		fprintf(stderr, "usage: %s <peer program>\n", argv[0]);
		return 2;
	}

	char name[64];
	snprintf(name, sizeof(name), "org.darlinghq.test.pasteboard.%d", (int) getpid());
	CFStringRef cfName = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
	PasteboardRef pasteboard = NULL;
	OSStatus status = PasteboardCreate(cfName, &pasteboard);
	expect(status == noErr && pasteboard != NULL, "PasteboardCreate: %d", (int) status);
	if (pasteboard == NULL)
		return 1;
	writeBoard(pasteboard, "from the first", "promised by the first");

	// the peer, with a pipe on each of its standard input and output
	int toPeer[2], fromPeer[2];
	pid_t child = -1;
	posix_spawn_file_actions_t actions;
	if (pipe(toPeer) == 0 && pipe(fromPeer) == 0) {
		posix_spawn_file_actions_init(&actions);
		posix_spawn_file_actions_adddup2(&actions, toPeer[0], STDIN_FILENO);
		posix_spawn_file_actions_adddup2(&actions, fromPeer[1], STDOUT_FILENO);
		posix_spawn_file_actions_addclose(&actions, toPeer[1]);
		posix_spawn_file_actions_addclose(&actions, fromPeer[0]);
		char* peerArgs[] = { argv[1], "peer", name, NULL };
		if (posix_spawn(&child, argv[1], &actions, NULL, peerArgs, environ) != 0)
			child = -1;
		posix_spawn_file_actions_destroy(&actions);
		close(toPeer[0]);
		close(fromPeer[1]);
	}
	expect(child > 0, "the peer %s was started", argv[1]);
	if (child <= 0)
		return 1;

	// the peer's lines, until it is ready
	FILE* peerOut = fdopen(fromPeer[0], "r");
	char line[512];
	Boolean ready = false;
	while (!ready && fgets(line, sizeof(line), peerOut) != NULL) {
		if (strcmp(line, "ready\n") == 0)
			ready = true;
		else
			fputs(line, stdout);
	}
	expect(ready, "the peer is ready");
	expect(g_kept == 1, "the first process kept its promise once (%d)", g_kept);
	if (ready)
		readBoard(pasteboard, "from the peer", "promised by the peer");
	close(toPeer[1]);
	while (fgets(line, sizeof(line), peerOut) != NULL)
		fputs(line, stdout);
	fclose(peerOut);
	int waitStatus = 0;
	expect(waitpid(child, &waitStatus, 0) == child && WIFEXITED(waitStatus) && WEXITSTATUS(waitStatus) == 0,
		"the peer passed (status %#x)", waitStatus);

	CFRelease(pasteboard);
	CFRelease(cfName);
	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
