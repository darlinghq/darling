// Copyright (C) 2026 Lubos Dolezel
//
// The exception handler of the process (Machine Exceptions): InstallExceptionHandler returns the handler it replaces
// (NULL the first time), NewExceptionHandlerUPP gives a routine pointer that InvokeExceptionHandlerUPP calls, and
// DisposeExceptionHandlerUPP takes it back. Darling never calls an installed handler (a hardware exception is
// delivered as if there were none), so this test does not raise one.
// Reference: Machine Exceptions in the Carbon Core reference; MachineExceptions.h.
//
//   carboncore_exception_handler
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_calls;
static ExceptionInformation *g_seen;

static OSStatus first(ExceptionInformation *info)
{
	g_calls++;
	g_seen = info;
	return -1;
}

static OSStatus second(ExceptionInformation *info)
{
	return noErr;
}

int main(void)
{
	ExceptionHandlerUPP upp1 = NewExceptionHandlerUPP(first);
	ExceptionHandlerUPP upp2 = NewExceptionHandlerUPP(second);
	ExceptionInformation info = { 0 };

	CHECK(upp1 != NULL && upp2 != NULL && upp1 != upp2);
	CHECK(InvokeExceptionHandlerUPP(&info, upp1) == -1);
	CHECK(g_calls == 1 && g_seen == &info);

	CHECK(InstallExceptionHandler(upp1) == NULL);
	CHECK(InstallExceptionHandler(upp2) == upp1);
	CHECK(InstallExceptionHandler(upp2) == upp2);
	CHECK(InstallExceptionHandler(NULL) == upp2);
	CHECK(InstallExceptionHandler(NULL) == NULL);
	CHECK(g_calls == 1);

	DisposeExceptionHandlerUPP(upp1);
	DisposeExceptionHandlerUPP(upp2);
	if (g_failures)
		printf("FAIL carboncore_exception_handler: %d check(s)\n", g_failures);
	else
		printf("PASS carboncore_exception_handler\n");
	return g_failures != 0;
}
