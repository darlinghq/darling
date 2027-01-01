// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <sys/sysctl.h>
#include <unistd.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(TFCrashSimulator)
DARLING_STUB_CLASS(TFDiagnosticFileCollectionCoordinator)
DARLING_STUB_CLASS(TFMultiDelegate)
DARLING_STUB_CLASS(TFTeaFoundationAssembly)

// Not a class of macOS: the result of TFCallbackScopeAny
DARLING_STUB_CLASS(DarlingTFCallbackScope)

// Is this process traced by a debugger? sysctl of Darling does not set P_TRACED yet, so there the answer is always NO.
EXPORT BOOL TFAmIBeingDebugged(void)
{
	int name[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid() };
	struct kinfo_proc process = { 0 };
	size_t size = sizeof(process);
	return sysctl(name, 4, &process, &size, NULL, 0) == 0 && size > 0 && (process.kp_proc.p_flag & P_TRACED);
}

// Stub: each call gives a new object, as on macOS. What it can do is not known. GUESS: the caller does not own it.
EXPORT id TFCallbackScopeAny(void)
{
	return [[[DarlingTFCallbackScope alloc] init] autorelease];
}

// Stub: macOS installs four signal handlers and an exception handler. What they do is not known, so crashes are not detected here.
EXPORT void TFSetupCrashDetector(void)
{
}

// Stub: what it does on macOS is not known.
EXPORT void TFCompletedStartup(void)
{
}
