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
#if defined(__i386__)
#include <emmintrin.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 ExceptionKind;

enum {
	kUnknownException = 0, kIllegalInstructionException = 1, kTrapException = 2,
	kAccessException = 3, kUnmappedMemoryException = 4, kExcludedMemoryException = 5,
	kReadOnlyMemoryException = 6, kUnresolvablePageFaultException = 7, kPrivilegeViolationException = 8,
	kTraceException = 9, kInstructionBreakpointException = 10, kDataBreakpointException = 11,
	kIntegerException = 12, kFloatingPointException = 13, kStackOverflowException = 14,
	kTaskTerminationException = 15, kTaskCreationException = 16, kDataAlignmentException = 17
};

#if defined(__i386__)
typedef struct MachineInformationIntel {
	unsigned long CS, DS, SS, ES, FS, GS, EFLAGS, EIP;
	unsigned long ExceptTrap, ExceptErr, ExceptAddr;
} MachineInformationIntel;
typedef struct RegisterInformationIntel {
	unsigned long EAX, EBX, ECX, EDX, ESI, EDI, EBP, ESP;
} RegisterInformationIntel;
typedef MachineInformationIntel MachineInformation;
typedef RegisterInformationIntel RegisterInformation;
typedef unsigned char FPRegIntel[10];
// X11's Xlib.h makes Status a macro, and programs include it before the Carbon headers
#pragma push_macro("Status")
#undef Status
typedef struct FPUInformationIntel {
	FPRegIntel Registers[8];
	unsigned short Control, Status, Tag, Opcode;
	unsigned int EIP, DP, DS;
} FPUInformationIntel;
#pragma pop_macro("Status")
typedef union Vector128Intel {
	__m128 s;
	__m128i si;
	__m128d sd;
	unsigned char c[16];
} Vector128Intel;
typedef struct VectorInformationIntel {
	Vector128Intel Registers[8];
} VectorInformationIntel;
typedef FPUInformationIntel FPUInformation;
typedef VectorInformationIntel VectorInformation;
#elif defined(__ppc__) && !__LP64__
typedef struct MachineInformationPowerPC {
	UnsignedWide CTR, LR, PC;
	unsigned long CRRegister, XER, MSR, MQ, ExceptKind, DSISR;
	UnsignedWide DAR, Reserved;
} MachineInformationPowerPC;
typedef struct RegisterInformationPowerPC {
	UnsignedWide R0, R1, R2, R3, R4, R5, R6, R7;
	UnsignedWide R8, R9, R10, R11, R12, R13, R14, R15;
	UnsignedWide R16, R17, R18, R19, R20, R21, R22, R23;
	UnsignedWide R24, R25, R26, R27, R28, R29, R30, R31;
} RegisterInformationPowerPC;
typedef MachineInformationPowerPC MachineInformation;
typedef RegisterInformationPowerPC RegisterInformation;
typedef struct FPUInformationPowerPC {
	UnsignedWide Registers[32];
	unsigned long FPSCR, Reserved;
} FPUInformationPowerPC;
typedef union Vector128 {
#ifdef __VEC__
	__vector unsigned int v;
#endif
	unsigned long l[4];
	unsigned short s[8];
	unsigned char c[16];
} Vector128;
typedef struct VectorInformationPowerPC {
	Vector128 Registers[32], VSCR;
	UInt32 VRsave;
} VectorInformationPowerPC;
typedef FPUInformationPowerPC FPUInformation;
typedef VectorInformationPowerPC VectorInformation;
#else
typedef struct MachineInformation MachineInformation;
typedef struct RegisterInformation RegisterInformation;
typedef struct FPUInformation FPUInformation;
typedef struct VectorInformation VectorInformation;
#endif

typedef struct OpaqueAreaID* AreaID;
typedef unsigned long MemoryReferenceKind;
enum {
	kWriteReference = 0, kReadReference = 1, kFetchReference = 2,
	writeReference = kWriteReference, readReference = kReadReference, fetchReference = kFetchReference
};
typedef struct MemoryExceptionInformation {
	AreaID theArea;
	LogicalAddress theAddress;
	OSStatus theError;
	MemoryReferenceKind theReference;
} MemoryExceptionInformation;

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
