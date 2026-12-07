/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The Authorization API of Mac OS X 10.5 (Security, Authorization.h): AuthorizationCreate, AuthorizationCopyRights,
 * AuthorizationCopyInfo, the external form, AuthorizationFree, and AuthorizationExecuteWithPrivileges with a
 * communications pipe (the tool is /bin/cat, so what is written comes back). Darling grants every right, so the
 * rights asked for are granted. Contract: Authorization Services Reference. Built for ppc as ppc_auth and for
 * x86_64 as x86_64_auth; prints a line for each check and a PASS line at the end.
 */
#include <Security/Authorization.h>
#include <Security/AuthorizationTags.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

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

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	AuthorizationRef authorization = NULL;
	OSStatus status = AuthorizationCreate(NULL, kAuthorizationEmptyEnvironment, kAuthorizationFlagDefaults, &authorization);
	expect(status == errAuthorizationSuccess && authorization != NULL, "AuthorizationCreate: %d", (int) status);

	AuthorizationItem item = { kAuthorizationRightExecute, 0, NULL, 0 };
	AuthorizationRights rights = { 1, &item };
	AuthorizationFlags flags = kAuthorizationFlagDefaults | kAuthorizationFlagInteractionAllowed | kAuthorizationFlagPreAuthorize | kAuthorizationFlagExtendRights;
	AuthorizationRights* granted = NULL;
	status = AuthorizationCopyRights(authorization, &rights, kAuthorizationEmptyEnvironment, flags, &granted);
	expect(status == errAuthorizationSuccess, "AuthorizationCopyRights(%s): %d", kAuthorizationRightExecute, (int) status);
	expect(granted != NULL && granted->count == 1 && granted->items[0].name != NULL && strcmp(granted->items[0].name, kAuthorizationRightExecute) == 0,
		"the right is among the granted ones");
	if (granted != NULL)
		expect(AuthorizationFreeItemSet(granted) == errAuthorizationSuccess, "AuthorizationFreeItemSet");
	status = AuthorizationCopyRights(authorization, &rights, kAuthorizationEmptyEnvironment, flags, NULL);
	expect(status == errAuthorizationSuccess, "AuthorizationCopyRights without the granted set: %d", (int) status);

	AuthorizationRef created = NULL;
	status = AuthorizationCreate(&rights, kAuthorizationEmptyEnvironment, flags, &created);
	expect(status == errAuthorizationSuccess && created != NULL, "AuthorizationCreate with rights: %d", (int) status);
	if (created != NULL)
		AuthorizationFree(created, kAuthorizationFlagDestroyRights);

	AuthorizationExternalForm form;
	status = AuthorizationMakeExternalForm(authorization, &form);
	expect(status == errAuthorizationSuccess, "AuthorizationMakeExternalForm: %d", (int) status);
	AuthorizationRef internal = NULL;
	status = AuthorizationCreateFromExternalForm(&form, &internal);
	expect(status == errAuthorizationSuccess && internal != NULL, "AuthorizationCreateFromExternalForm: %d", (int) status);
	if (internal != NULL)
		expect(AuthorizationFree(internal, kAuthorizationFlagDefaults) == errAuthorizationSuccess, "AuthorizationFree of it");

	// the tool runs with the communications pipe as its standard input and output
	FILE* pipe = NULL;
	char* arguments[] = { NULL };
	status = AuthorizationExecuteWithPrivileges(authorization, "/bin/cat", kAuthorizationFlagDefaults, arguments, &pipe);
	expect(status == errAuthorizationSuccess && pipe != NULL, "AuthorizationExecuteWithPrivileges(/bin/cat): %d", (int) status);
	if (pipe != NULL) {
		char line[64] = "";
		fputs("through the tool\n", pipe);
		fflush(pipe);
		expect(fgets(line, sizeof(line), pipe) != NULL && strcmp(line, "through the tool\n") == 0, "the tool echoes what it is sent: \"%s\"",
			strtok(line, "\n") ? line : "");
		fclose(pipe);
		int waitStatus = 0;
		expect(wait(&waitStatus) > 0 && WIFEXITED(waitStatus) && WEXITSTATUS(waitStatus) == 0, "the tool ended (status %#x)", waitStatus);
	}
	status = AuthorizationExecuteWithPrivileges(authorization, "/nonexistent/tool", kAuthorizationFlagDefaults, arguments, NULL);
	expect(status == errAuthorizationToolExecuteFailure, "a tool that does not exist is errAuthorizationToolExecuteFailure: %d", (int) status);
	status = AuthorizationExecuteWithPrivileges(authorization, "/bin/cat", 1, arguments, NULL);
	expect(status == errAuthorizationInvalidFlags, "reserved options are errAuthorizationInvalidFlags: %d", (int) status);

	expect(AuthorizationFree(authorization, kAuthorizationFlagDefaults) == errAuthorizationSuccess, "AuthorizationFree");
	expect(AuthorizationFree(NULL, kAuthorizationFlagDefaults) == errAuthorizationInvalidRef, "AuthorizationFree(NULL) is errAuthorizationInvalidRef");

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
