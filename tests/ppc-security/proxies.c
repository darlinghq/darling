/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The proxies of SCDynamicStoreCopyProxies (SystemConfiguration), in a process and in another one, which can be of
 * another architecture:
 *
 *   proxies              prints the proxy settings, one "key = value" line each, sorted
 *   proxies <other>      sets an HTTP and an HTTPS proxy in the environment Darling takes them from, and checks
 *                        that this process and "<other>" see the same settings and that they are the ones set
 *
 * Built for ppc as ppc_proxies and for x86_64 as x86_64_proxies. Prints a line for each check and a PASS line at
 * the end. Contract: System Configuration Framework Reference (SCDynamicStoreCopySpecific.h).
 */
#include <SystemConfiguration/SystemConfiguration.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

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

static int compareStrings(const void* a, const void* b)
{
	return strcmp(*(char* const*) a, *(char* const*) b);
}

// The settings as sorted "key = value" lines
static void describe(char* out, size_t size)
{
	out[0] = 0;
	CFDictionaryRef proxies = SCDynamicStoreCopyProxies(NULL);
	if (proxies == NULL)
		return;
	CFIndex count = CFDictionaryGetCount(proxies);
	const void* keys[64];
	const void* values[64];
	char lines[64][160];
	char* sorted[64];
	if (count > 64)
		count = 64;
	CFDictionaryGetKeysAndValues(proxies, keys, values);
	for (CFIndex i = 0; i < count; i++) {
		char key[64] = "", value[96] = "";
		CFStringGetCString((CFStringRef) keys[i], key, sizeof(key), kCFStringEncodingUTF8);
		if (CFGetTypeID(values[i]) == CFNumberGetTypeID()) {
			long long number = 0;
			CFNumberGetValue((CFNumberRef) values[i], kCFNumberLongLongType, &number);
			snprintf(value, sizeof(value), "%lld", number);
		} else if (CFGetTypeID(values[i]) == CFStringGetTypeID()) {
			CFStringGetCString((CFStringRef) values[i], value, sizeof(value), kCFStringEncodingUTF8);
		} else {
			snprintf(value, sizeof(value), "<type %lu>", (unsigned long) CFGetTypeID(values[i]));
		}
		snprintf(lines[i], sizeof(lines[i]), "%s = %s\n", key, value);
		sorted[i] = lines[i];
	}
	qsort(sorted, count, sizeof(char*), compareStrings);
	for (CFIndex i = 0; i < count; i++)
		strlcat(out, sorted[i], size);
	CFRelease(proxies);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	static char mine[8192], theirs[8192];
	if (argc == 1) {
		describe(mine, sizeof(mine));
		fputs(mine, stdout);
		return 0;
	}

	setenv("http_proxy", "http://proxy.example.org:3128/", 1);
	setenv("https_proxy", "http://secure.example.org:8443/", 1);
	unsetenv("ftp_proxy");
	describe(mine, sizeof(mine));
	expect(strstr(mine, "HTTPEnable = 1\n") && strstr(mine, "HTTPProxy = proxy.example.org\n") && strstr(mine, "HTTPPort = 3128\n"),
		"this process sees the HTTP proxy");
	expect(strstr(mine, "HTTPSEnable = 1\n") && strstr(mine, "HTTPSProxy = secure.example.org\n") && strstr(mine, "HTTPSPort = 8443\n"),
		"and the HTTPS proxy");
	expect(strstr(mine, "FTPEnable = 0\n") != NULL, "and no FTP proxy");

	int out[2];
	pid_t child = -1;
	if (pipe(out) == 0) {
		posix_spawn_file_actions_t actions;
		posix_spawn_file_actions_init(&actions);
		posix_spawn_file_actions_adddup2(&actions, out[1], STDOUT_FILENO);
		posix_spawn_file_actions_addclose(&actions, out[0]);
		char* otherArgs[] = { argv[1], NULL };
		if (posix_spawn(&child, argv[1], &actions, NULL, otherArgs, environ) != 0)
			child = -1;
		posix_spawn_file_actions_destroy(&actions);
		close(out[1]);
	}
	expect(child > 0, "%s was started", argv[1]);
	if (child > 0) {
		size_t used = 0;
		ssize_t got;
		while (used < sizeof(theirs) - 1 && (got = read(out[0], theirs + used, sizeof(theirs) - 1 - used)) > 0)
			used += got;
		theirs[used] = 0;
		int waitStatus = 0;
		waitpid(child, &waitStatus, 0);
		expect(WIFEXITED(waitStatus) && WEXITSTATUS(waitStatus) == 0, "it ended (status %#x)", waitStatus);
		expect(strcmp(mine, theirs) == 0, "it sees the same settings:\n%s", theirs);
	}
	close(out[0]);
	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
