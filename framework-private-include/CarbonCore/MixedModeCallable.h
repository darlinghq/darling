/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The procedure pointers (UPPs) that a program gives to the Toolbox and that the Toolbox calls later, from any thread: a dialog's user items, a
   Time Manager task's routine, a sound channel's callback and double-back routines. In the Mixed Mode Manager's terms (Inside Macintosh:
   PowerPC System Software, "Mixed Mode Manager") a UPP is a routine descriptor, or, for a PowerPC routine that a PowerPC caller runs, the
   routine's transition vector (a pair of code address and table of contents, Mac OS Runtime Architectures); the manager's CallUniversalProc is
   what runs either. The frameworks of Darling are Mach-O code that calls a pointer as a function, which a transition vector is not. A
   program that runs PEF code (LaunchCFMApp) therefore installs a converter here, and a framework calls _MixedModeCallable on a UPP it has got
   from a program before it calls it: the result is a pointer that can be called as a function, which for a pointer that already can be (a
   function of a Mach-O image, as every program of the other architectures gives) is the pointer itself. NULL stays NULL.
   Not an Apple API: a private interface between Darling's frameworks and the launcher (like _MemorySetRecordHeap). */
#ifndef _MIXED_MODE_CALLABLE_H_
#define _MIXED_MODE_CALLABLE_H_

#ifdef __cplusplus
extern "C" {
#endif

struct MixedModeCallableHook
{
	void* ctx;
	/* The function-callable pointer for proc; any thread, any number of times for the same proc (the same answer) */
	void* (*callable)(void* ctx, void* proc);
};

/* NULL removes the converter. The structure is copied. Called once by the launcher, before the program runs. */
void _MixedModeSetCallableHook(const struct MixedModeCallableHook* hook);

void* _MixedModeCallable(void* proc);

#ifdef __cplusplus
}
/* a UPP of any pointer type */
template <typename T> static inline T _MixedModeCallableProc(T proc) { return (T) _MixedModeCallable((void*) proc); }
#else
#define _MixedModeCallableProc(proc) ((__typeof__(proc)) _MixedModeCallable((void*) (proc)))
#endif

#endif
