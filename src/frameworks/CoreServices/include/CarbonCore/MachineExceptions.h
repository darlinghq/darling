/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The exception handler of the process (Machine Exceptions, deprecated in Mac OS X 10.8). The machine, register,
// floating-point and vector state that an ExceptionInformation points to is not described here: Darling never
// calls the handler, so nothing fills it in (see MachineExceptions.c).
#ifndef __MACHINEEXCEPTIONS__
#define __MACHINEEXCEPTIONS__

#include <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 ExceptionKind;

typedef struct MachineInformation MachineInformation;
typedef struct RegisterInformation RegisterInformation;
typedef struct FPUInformation FPUInformation;
typedef struct VectorInformation VectorInformation;
typedef struct MemoryExceptionInformation MemoryExceptionInformation;

union ExceptionInfo {
	MemoryExceptionInformation *memoryInfo;
};
typedef union ExceptionInfo ExceptionInfo;

struct ExceptionInformation {
	ExceptionKind theKind;
	MachineInformation *machineState;
	RegisterInformation *registerImage;
	FPUInformation *FPUImage;
	ExceptionInfo info;
	VectorInformation *vectorImage;
};
typedef struct ExceptionInformation ExceptionInformation;

typedef OSStatus (*ExceptionHandlerProcPtr)(ExceptionInformation *theException);
typedef ExceptionHandlerProcPtr ExceptionHandlerUPP;
typedef ExceptionHandlerUPP ExceptionHandlerTPP;

ExceptionHandlerUPP NewExceptionHandlerUPP(ExceptionHandlerProcPtr userRoutine);
void DisposeExceptionHandlerUPP(ExceptionHandlerUPP userUPP);
OSStatus InvokeExceptionHandlerUPP(ExceptionInformation *theException, ExceptionHandlerUPP userUPP);

ExceptionHandlerTPP InstallExceptionHandler(ExceptionHandlerTPP theHandler);

#ifdef __cplusplus
}
#endif

#endif
