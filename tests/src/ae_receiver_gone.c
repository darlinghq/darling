// Copyright (C) 2026 Darling contributors
//
// AE: what AESendMessage() returns when the receiver has ended, and that a sender that wants no reply (kAENoReply) does
// not wait for the receiver to handle the event. Contract: AESendMessage and the Apple Event Manager result codes,
// procNotFound (-600): no eligible process with the specified process ID. A receiver that ends because of the event
// did get it, so the result is noErr.
// The receivers are copies of this program. cc: -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { kRounds = 30, kReady = 3 };

extern char** environ;
static int g_failures;
#define CHECK(cond, ...) do { \
	int ok = (cond); printf(ok ? "ok: " : "FAIL: "); printf(__VA_ARGS__); printf("\n"); if (!ok) g_failures++; \
} while (0)

static OSErr answer(const AppleEvent* event, AppleEvent* reply, SRefCon refcon) { return noErr; }
static OSErr sleepLong(const AppleEvent* event, AppleEvent* reply, SRefCon refcon) { sleep(3); return noErr; }
static OSErr end(const AppleEvent* event, AppleEvent* reply, SRefCon refcon) { _exit(0); }

static int receive(void)
{
	AEInstallEventHandler('test', 'answ', answer, 0, false);
	AEInstallEventHandler('test', 'slow', sleepLong, 0, false);
	AEInstallEventHandler('test', 'quit', end, 0, false);
	write(kReady, "r", 1);
	CFRunLoopRun();
	return 0;
}

static OSStatus send(pid_t pid, AEEventID eventID, AESendMode mode)
{
	AEAddressDesc target;
	AppleEvent event, reply = { typeNull, NULL };

	AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target);
	AECreateAppleEvent('test', eventID, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	OSStatus status = AESendMessage(&event, &reply, mode, 600);
	AEDisposeDesc(&reply);
	AEDisposeDesc(&event);
	AEDisposeDesc(&target);
	return status;
}

// a receiver that has answered an event
static pid_t startReceiver(char* program)
{
	int ends[2];
	char byte;
	pid_t pid = 0;
	char* arguments[] = { program, "receive", NULL };
	posix_spawn_file_actions_t actions;

	pipe(ends);
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, ends[1], kReady);
	posix_spawn(&pid, program, &actions, NULL, arguments, environ);
	posix_spawn_file_actions_destroy(&actions);
	close(ends[1]);
	read(ends[0], &byte, 1);
	close(ends[0]);
	if (send(pid, 'answ', kAEWaitReply) != noErr) {
		printf("FAIL: the receiver does not answer\n");
		g_failures++;
	}
	return pid;
}

static void stopReceiver(pid_t pid)
{
	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc > 1)
		return receive();

	pid_t pid = startReceiver(argv[0]);
	CHECK(send(pid, 'answ', kAENoReply) == noErr, "an event without a reply is sent");
	uint64_t start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
	OSStatus first = send(pid, 'slow', kAENoReply), second = send(pid, 'answ', kAENoReply);
	uint64_t took = (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start) / NSEC_PER_MSEC;
	CHECK(first == noErr && second == noErr && took < 1500, "events to a busy receiver are sent without waiting for it (%d, %d, %llu ms)", (int) first, (int) second, took);
	stopReceiver(pid);

	int gone[2] = { 0, 0 };
	for (int i = 0; i < 2 * kRounds; i++) {
		pid = startReceiver(argv[0]);
		stopReceiver(pid);
		gone[i % 2] += send(pid, 'answ', i % 2 ? kAEWaitReply : kAENoReply) == procNotFound;
	}
	CHECK(gone[0] == kRounds, "without a reply: procNotFound for %d of %d receivers that ended", gone[0], kRounds);
	CHECK(gone[1] == kRounds, "with a reply: procNotFound for %d of %d receivers that ended", gone[1], kRounds);

	int sent = 0;
	for (int i = 0; i < kRounds; i++) {
		pid = startReceiver(argv[0]);
		sent += send(pid, 'quit', kAENoReply) == noErr;
		waitpid(pid, NULL, 0);
	}
	CHECK(sent == kRounds, "noErr for %d of %d receivers that end because of the event", sent, kRounds);

	printf(g_failures ? "FAIL: %d\n" : "PASS: ae_receiver_gone\n", g_failures);
	return g_failures != 0;
}
