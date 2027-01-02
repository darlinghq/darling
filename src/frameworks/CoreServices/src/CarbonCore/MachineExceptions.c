/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The exception handler of the process (Machine Exceptions): InstallExceptionHandler sets the one handler of the
// process and returns the one it replaces (NULL when there was none). Darling keeps the handler but never calls it:
// a hardware exception takes the usual path of signals and Mach exceptions, as if no handler had been installed.
// The routine pointers (UPPs) are the routines themselves.
// Reference: Machine Exceptions in the Carbon Core reference; MachineExceptions.h (deprecated in Mac OS X 10.8).
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MachineExceptions.h>

static ExceptionHandlerTPP g_handler;

ExceptionHandlerTPP InstallExceptionHandler(ExceptionHandlerTPP theHandler)
{
	return __atomic_exchange_n(&g_handler, theHandler, __ATOMIC_SEQ_CST);
}

ExceptionHandlerUPP NewExceptionHandlerUPP(ExceptionHandlerProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeExceptionHandlerUPP(ExceptionHandlerUPP userUPP)
{
}

OSStatus InvokeExceptionHandlerUPP(ExceptionInformation *theException, ExceptionHandlerUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(theException);
}
