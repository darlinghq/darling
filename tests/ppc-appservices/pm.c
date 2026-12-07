/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The Process Manager (HIServices, Processes.h) from ppc code: the serial number of the current process and of a
 * process ID, the process list (GetNextProcess), GetProcessInformation, GetFrontProcess and SameProcess, and the
 * errors for processes that do not exist. Contract: Process Manager Reference. Built for ppc as ppc_pm and for x86_64
 * as x86_64_pm; prints a line for each check and a PASS line at the end.
 */
#if defined(__ppc__)
#include <HIServices/Processes.h> // the headers of the tree
#include <CarbonCore/MacErrors.h>
#else
#include <ApplicationServices/ApplicationServices.h> // the SDK's
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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
	ProcessSerialNumber current = { 0, 0 }, byPID = { 0, 0 };
	OSErr err = GetCurrentProcess(&current);
	expect(err == noErr && (current.highLongOfPSN != 0 || current.lowLongOfPSN != 0), "GetCurrentProcess: %d", (int) err);
	OSStatus status = GetProcessForPID(getpid(), &byPID);
	Boolean same = false;
	expect(status == noErr && SameProcess(&current, &byPID, &same) == noErr && same,
		"GetProcessForPID(getpid()) is the current process: %d", (int) status);
	ProcessSerialNumber currentConstant = { 0, kCurrentProcess };
	same = false;
	expect(SameProcess(&currentConstant, &current, &same) == noErr && same, "kCurrentProcess is the current process");
	pid_t pid = 0;
	status = GetProcessPID(&current, &pid);
	expect(status == noErr && pid == getpid(), "GetProcessPID: %d, %d", (int) status, (int) pid);

	// The list has this process
	ProcessSerialNumber psn = { 0, kNoProcess };
	int count = 0;
	Boolean found = false;
	while (count < 10000 && GetNextProcess(&psn) == noErr) {
		count++;
		same = false;
		if (SameProcess(&psn, &current, &same) == noErr && same)
			found = true;
	}
	expect(count > 0 && found, "GetNextProcess lists %d processes, this one among them", count);
	expect(psn.highLongOfPSN == 0 && psn.lowLongOfPSN == kNoProcess, "the end of the list is kNoProcess");

	// GetProcessInformation
	ProcessInfoRec info;
	Str255 name;
	memset(&info, 0, sizeof(info));
	info.processInfoLength = sizeof(info);
	info.processName = name;
	err = GetProcessInformation(&current, &info);
	same = false;
	expect(err == noErr && SameProcess(&info.processNumber, &current, &same) == noErr && same,
		"GetProcessInformation: %d, the serial number is the current one", (int) err);
	expect(info.processType == 'APPL' && info.processInfoLength == sizeof(info), "its type is APPL and its length is kept");
	expect(name[0] > 0, "it has a name of %d characters", (int) name[0]);
	memset(&info, 0, sizeof(info));
	err = GetProcessInformation(&current, &info);
	expect(err == paramErr, "a record of length 0 is paramErr: %d", (int) err);

	// The front process is one of the list
	ProcessSerialNumber front = { 0, 0 };
	err = GetFrontProcess(&front);
	pid_t frontPID = 0;
	expect(err == noErr && GetProcessPID(&front, &frontPID) == noErr && frontPID > 0, "GetFrontProcess: %d, pid %d",
		(int) err, (int) frontPID);

	// Processes that do not exist
	ProcessSerialNumber none = { 0, 0 };
	expect(GetProcessForPID(-1, &none) == procNotFound, "GetProcessForPID(-1) is procNotFound");
	ProcessSerialNumber bogus = { 0x7fff, 0x7fffffff };
	expect(GetNextProcess(&bogus) == procNotFound, "GetNextProcess of a serial number that does not exist is procNotFound");
	expect(GetProcessInformation(&bogus, &info) != noErr, "GetProcessInformation of it fails");

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
