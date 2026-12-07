// Copyright (C) 2026 Lubos Dolezel
//
// The data of a keychain item another application created. On macOS, the item's access trusts the application that
// created it, and another one gets its data once the user allows it in a confirmation dialog. Darling has no agent
// to show one: it answers the confirmation as a user who allows it, as its security features are there for
// compatibility only. So:
//
// - an item this program adds can be read by security(1), another application;
// - an item security(1) adds can be read by this program, also with user interaction turned off
//   (SecKeychainSetUserInteractionAllowed), as nothing is shown;
// - this program can change the access of that item (SecKeychainItemSetAccess).
//
// Contract: Keychain Services Reference (SecKeychain.h, SecKeychainItem.h, SecAccess.h), security(1)
// (find-generic-password -w prints the password alone). Prints a line for each check and PASS or FAIL at the end.
#include <Security/Security.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern char** environ;

#define ACCOUNT "darling-account"
#define SECRET "s3cr3t of this program"
#define TOOL_SECRET "s3cr3t of security(1)"

static int g_failures;

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s: ", ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

// Runs security(1) with the arguments and returns its exit status; its output (up to size - 1 bytes) is in out
static int runTool(char* out, size_t size, char* const args[])
{
	int fds[2];
	posix_spawn_file_actions_t actions;
	pid_t child = -1;
	size_t length = 0;
	int status = -1;

	out[0] = 0;
	if (pipe(fds) != 0)
		return -1;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
	posix_spawn_file_actions_addclose(&actions, fds[0]);
	if (posix_spawn(&child, "/usr/bin/security", &actions, NULL, args, environ) != 0)
		child = -1;
	posix_spawn_file_actions_destroy(&actions);
	close(fds[1]);
	ssize_t n;
	while (child > 0 && length < size - 1 && (n = read(fds[0], out + length, size - 1 - length)) > 0)
		length += n;
	out[length] = 0;
	close(fds[0]);
	if (child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status))
		return WEXITSTATUS(status);
	return -1;
}

static void chomp(char* s)
{
	size_t n = strlen(s);
	while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r'))
		s[--n] = 0;
}

int main(void)
{
	char service[96], toolService[96], out[256];
	setvbuf(stdout, NULL, _IONBF, 0);
	// process IDs start again with each container, so the time makes the names unique
	snprintf(service, sizeof(service), "org.darlinghq.test.crossapp.%ld.%d", (long) time(NULL), (int) getpid());
	snprintf(toolService, sizeof(toolService), "org.darlinghq.test.crossapp.tool.%ld.%d", (long) time(NULL), (int) getpid());

	// an item of this program, read by security(1)
	SecKeychainItemRef item = NULL;
	OSStatus status = SecKeychainAddGenericPassword(NULL, (UInt32) strlen(service), service, (UInt32) strlen(ACCOUNT), ACCOUNT,
		(UInt32) strlen(SECRET), SECRET, &item);
	expect(status == errSecSuccess && item != NULL, "SecKeychainAddGenericPassword: %d", (int) status);
	char* find[] = { "security", "find-generic-password", "-s", service, "-a", ACCOUNT, "-w", NULL };
	int rc = runTool(out, sizeof(out), find);
	chomp(out);
	expect(rc == 0 && strcmp(out, SECRET) == 0, "security(1) reads the password of this program's item (exit %d, \"%s\")", rc, out);

	// an item of security(1), read by this program
	char* add[] = { "security", "add-generic-password", "-s", toolService, "-a", ACCOUNT, "-w", TOOL_SECRET, NULL };
	rc = runTool(out, sizeof(out), add);
	expect(rc == 0, "security(1) adds an item (exit %d)", rc);
	// the item itself, without its data, needs no confirmation
	SecKeychainItemRef toolItem = NULL;
	status = SecKeychainFindGenericPassword(NULL, (UInt32) strlen(toolService), toolService, (UInt32) strlen(ACCOUNT), ACCOUNT,
		NULL, NULL, &toolItem);
	expect(status == errSecSuccess && toolItem != NULL, "this program finds security(1)'s item: %d", (int) status);
	UInt32 length = 0;
	void* data = NULL;
	status = SecKeychainFindGenericPassword(NULL, (UInt32) strlen(toolService), toolService, (UInt32) strlen(ACCOUNT), ACCOUNT,
		&length, &data, NULL);
	expect(status == errSecSuccess && length == strlen(TOOL_SECRET) && data != NULL && memcmp(data, TOOL_SECRET, length) == 0,
		"this program reads the password of security(1)'s item: %d", (int) status);
	if (data != NULL)
		SecKeychainItemFreeContent(NULL, data);

	// the same with user interaction turned off
	SecKeychainSetUserInteractionAllowed(false);
	data = NULL;
	status = SecKeychainFindGenericPassword(NULL, (UInt32) strlen(toolService), toolService, (UInt32) strlen(ACCOUNT), ACCOUNT,
		&length, &data, NULL);
	expect(status == errSecSuccess && length == strlen(TOOL_SECRET) && data != NULL && memcmp(data, TOOL_SECRET, length) == 0,
		"and with user interaction turned off: %d", (int) status);
	if (data != NULL)
		SecKeychainItemFreeContent(NULL, data);
	SecKeychainSetUserInteractionAllowed(true);

	// the access of security(1)'s item can be changed by this program
	if (toolItem != NULL) {
		SecAccessRef access = NULL;
		status = SecKeychainItemCopyAccess(toolItem, &access);
		expect(status == errSecSuccess && access != NULL, "SecKeychainItemCopyAccess: %d", (int) status);
		if (access != NULL) {
			status = SecKeychainItemSetAccess(toolItem, access);
			expect(status == errSecSuccess, "SecKeychainItemSetAccess: %d", (int) status);
			CFRelease(access);
		}
	}

	if (item != NULL) {
		expect(SecKeychainItemDelete(item) == errSecSuccess, "this program's item is deleted");
		CFRelease(item);
	}
	if (toolItem != NULL) {
		expect(SecKeychainItemDelete(toolItem) == errSecSuccess, "security(1)'s item is deleted");
		CFRelease(toolItem);
	}

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
