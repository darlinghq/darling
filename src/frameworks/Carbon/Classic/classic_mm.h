/* SPDX-License-Identifier: GPL-3.0-only */
/* Mixed Mode on the classic image (plan task C6): what a universal procedure pointer (UPP) that a 68k program or Carbon calls
   stands for. A UPP that does not start with 0xAAFE is a classic 68k pointer and is code (RT 6-5, 6-6). One that does is a
   RoutineDescriptor (MixedMode.yaml, shared parser cfm_rd_parse); its 68k record's procDescriptor is either classic 68k code
   or the transition vector of a CFM-68K routine (RT 6-7, 6-8), entered with A1 = vector + 4 and the C convention (RT 2-13,
   5-4..5-7).

   Which of the two is decided by the registry of the data sections ("worlds") that a loader prepared (GUESS C84): a
   procDescriptor is a transition vector when it is even, lies inside a registered world and its second long equals that
   world's A5, the vector lying wholly in that world. With several 68k records (a fat CFM-68K plus classic 68k resource, RT 7-6)
   the one that is a vector is taken. A descriptor with no 68k record and one PowerPC record is a PowerPC routine: its procDescriptor is
   the routine's transition vector, which the engine calls natively when the process can run PowerPC code (PowerPC System Software,
   Mixed Mode Manager: a 68k caller of a PowerPC routine goes through such a descriptor; GUESS C160). Pure: memory is read through a
   callback, so no engine is needed to test it. */
#ifndef CLASSIC_MM_H
#define CLASSIC_MM_H

#include <stddef.h>
#include <stdint.h>

#include "../LaunchCFMApp/cfm_mixedmode.h"

enum classic_mm_status {
	CLASSIC_MM_OK,
	CLASSIC_MM_ERR_RECORD,         /* starts with 0xAAFE but is not a readable RoutineDescriptor */
	CLASSIC_MM_ERR_POWERPC,        /* no 68k record and several PowerPC records (the selector-dispatched form): not served */
	CLASSIC_MM_ERR_AMBIGUOUS,      /* several 68k records, not exactly one a CFM-68K vector (the selector-dispatched form): not served */
	CLASSIC_MM_ERR_PROCINFO,       /* a procInfo that does not decode, or is register-based (not served for a JSR to a descriptor) */
	CLASSIC_MM_ERR_STACK,          /* the caller's arguments cannot be read */
	CLASSIC_MM_ERR_HALF_PREPARED,  /* procDescriptor inside a registered world, but the vector does not lie wholly in it, is unreadable or its second long is not that world's A5 */
	CLASSIC_MM_ERR_ISA,            /* NewRoutineDescriptor with an ISA that is neither 68k nor PowerPC */
	CLASSIC_MM_ERR_MEMORY,         /* no memory for a routine descriptor */
	CLASSIC_MM_ERR_SELECTOR,       /* a selector of _MixedModeDispatch that is not served */
};

/* What to run: pc, and for a transition vector A1 = vector + 4 and cframe = 1 (the callee takes the C convention whatever the caller's).
   proc_info is the procInfo of the record chosen, 0 for a pointer that is not a descriptor (a trap served for a JSR to a descriptor needs it).
   powerpc: the record is a PowerPC one, pc is the routine's transition vector (as the record holds it, not masked) and a1 and cframe are 0 */
struct classic_mm_target {
	uint32_t pc;
	uint32_t a1;
	int cframe;
	uint32_t proc_info;
	int is_descriptor;  /* the pointer was a routine descriptor (its procInfo may be 0 too), not a classic 68k pointer */
	int powerpc;
};

/* Registers the data section of a prepared CFM-68K fragment: [data_start, data_start + length) with its A5. Zero (and nothing
   registered) when length is 0, the range wraps past 4 GiB, overlaps a registered world or the table (CLASSIC_MM_MAX_WORLDS) is full. */
enum { CLASSIC_MM_MAX_WORLDS = 32 };  /* one per fragment with vectors: the application's, and a library's for each connection with a plug-in's */
int classic_mm_register_world(uint32_t data_start, uint32_t length, uint32_t a5);

/* Removes the world that was registered with data_start (a closed fragment's, or a test's before the next one). 1 when it was there, 0
   when no world starts there. */
int classic_mm_unregister_world(uint32_t data_start);

/* Resolves upp for a 68k caller (read: guest memory, as cfm_rd_read). CLASSIC_MM_OK fills *out; any other status leaves it alone.
   addr_mask is the program's address mask (0x00FFFFFF in a 24-bit program, else 0): a procDescriptor is looked up through it, since a
   24-bit pointer may carry Memory Manager flag bits in its high byte. */
enum classic_mm_status classic_mm_resolve(cfm_rd_read read, void *ctx, uint32_t addr_mask, uint32_t upp, struct classic_mm_target *out);

/* The arguments of a classic 68k caller that JSRs to a descriptor (the trap 0xAAFE, RT 6-15 to 6-17), read by the record's procInfo from its
   stack. sp is the address of the return address that the JSR pushed. A Pascal frame is, up from sp: that return address, the parameters last to
   first (a byte in the first byte of a 2-byte slot, a word, a long), then the result space; the callee pops the parameters (pop bytes: the
   caller of this pops the return address itself). A C frame is the return address then the parameters as longs, first nearest; the result is in
   D0 and the caller pops. args[] are narrowed to their sizes. */
struct classic_mm_args {
	uint32_t args[CFM_MM_MAX_PARAMS];
	unsigned count, result_size;
	uint32_t result_at;   /* Pascal: the address of the result space, 0 when there is no result; C: 0 */
	uint32_t pop;         /* Pascal: the bytes of parameters the callee pops; C: the callee-pops figure of the generated row (Navigation), 0 for the others */
	int pascal;
};
enum classic_mm_status classic_mm_collect_args(cfm_rd_read read, void *ctx, uint32_t sp, uint32_t proc_info, struct classic_mm_args *out);

/* The routines that a CFM-68K program imports by name and the classic engine serves itself: from InterfaceLib the three of Mixed Mode (plan C6-6,
   GUESS C90 and C91), NewGestalt (plan C5) and StdFilterProc (Pascal), from AppearanceLib the 30 of Appearance 1.0.1 (GUESS C109, C124, C125). The two
   Mixed Mode ones that the book declares pascal take the Pascal frame (the callee pops its
   parameters, a function's result is left in the caller's result space), as the two Appearance ones do; CallUniversalProc is variadic C: the caller
   pops, the result is in D0. NewGestalt takes the C frame with a callee that pops: selector, then the selector function's UPP, as longs, the OSErr in D0. */
enum classic_mm_import {
	CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR,
	CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR,
	CLASSIC_MM_CALL_UNIVERSAL_PROC,
	CLASSIC_MM_NEW_GESTALT,
	CLASSIC_MM_STD_FILTER_PROC,  /* the standard filter procedure, whose address _GetStdFilterProc also gives a 68k program (classic_dialogs.c) */
	CLASSIC_MM_APPEARANCE_FIRST,  /* the 30 AppearanceLib imports follow, in the order of the generated rows (by name) */
	CLASSIC_MM_APPEARANCE_COUNT = 30,
	CLASSIC_MM_NAVIGATION_FIRST = CLASSIC_MM_APPEARANCE_FIRST + CLASSIC_MM_APPEARANCE_COUNT,  /* the NavigationLib imports, by name */
	CLASSIC_MM_NAVIGATION_COUNT = 11,
	CLASSIC_MM_IMPORT_COUNT = CLASSIC_MM_NAVIGATION_FIRST + CLASSIC_MM_NAVIGATION_COUNT,
};

const char *classic_mm_import_name(enum classic_mm_import which);

/* Which import the library and symbol name are, or -1 when they are not one of the table (enum classic_mm_import) */
int classic_mm_import_find(const char *library, const char *symbol);

/* Whether the library has a name in the import table (InterfaceLib, AppearanceLib, NavigationLib), so that a symbol of it could be served */
int classic_mm_import_has_library(const char *library);

/* The same by the symbol alone, whatever its library: for a caller that has no library name (GUESS C109) */
int classic_mm_import_find_symbol(const char *symbol);

/* The parameters of a call of an import, read from the stack. sp is the address of the return address the call pushed.
   New and DisposeRoutineDescriptor: a holds their parameters (proc, procInfo, isa; the descriptor) in a.args with the Pascal frame's pop and
   result_at (New's 4-byte result space). CallUniversalProc: upp and proc_info are its own two parameters and a.args the routine's, which the
   caller pushed as C longs whatever the routine's own convention is (narrow ones in the low bytes), narrowed to the sizes proc_info names.
   NewGestalt: a.args holds the selector and the UPP, a.pop is 8. The Appearance ones: a.args the parameters of their Pascal frame (window,
   brush, update), with the pop and result_at. Every import served by the Pascal default (New, Dispose and the Appearance ones) gets the
   table's own proc_info. The Navigation ones: a.args the C frame's longs (narrowed), a.pop the generated figure, a.result_at 0 (the result is
   D0's); proc_info is the table's. */
struct classic_mm_import_call {
	struct classic_mm_args a;
	uint32_t upp, proc_info;
};
enum classic_mm_status classic_mm_import_args(cfm_rd_read read, void *ctx, enum classic_mm_import which, uint32_t sp,
	struct classic_mm_import_call *out);

/* NewRoutineDescriptor for a 68k process (GUESS C90): the descriptors that were made, so that one (proc, procInfo) is one descriptor and
   DisposeRoutineDescriptor, which frees nothing, does not make the next call of New leak. */
struct classic_mm_pool {
	struct classic_mm_made { uint32_t proc, proc_info, isa, upp; } *made;
	size_t count, capacity;
};
void classic_mm_pool_free(struct classic_mm_pool *pool);

/* The guest memory a descriptor is made in: a zeroed block of size bytes, by its host pointer and its guest address; nonzero on success */
struct classic_mm_mem {
	void *ctx;
	int (*alloc)(void *ctx, uint32_t size, uint8_t **host, uint32_t *guest);
};

/* NewRoutineDescriptor(proc, procInfo, isa): *upp is 0 for a proc of 0 (before anything else is checked, as the book orders it); otherwise a
   32-byte descriptor (version 7, one record with the ISA, kUseNativeISA and procDescriptor = proc) that classic_mm_resolve reads as
   it does any other, whatever proc is: for kPowerPCISA proc is a PowerPC routine's transition vector (what FindSymbol gives a 68k caller).
   A procInfo that does not decode and an ISA that is neither 68k nor PowerPC are refused. One (proc, procInfo, isa) is one descriptor. */
enum classic_mm_status classic_mm_new_descriptor(struct classic_mm_pool *pool, const struct classic_mm_mem *mem, uint32_t proc,
	uint32_t proc_info, uint32_t isa, uint32_t *upp);

/* _MixedModeDispatch (0xAA59), the trap a classic 68k program reaches NewRoutineDescriptor and DisposeRoutineDescriptor through (the selector
   in D0.W: 0 and 1, the generated trap list from Multiversal's MixedMode.yaml). The frame is Pascal: from sp up the return address, then the
   parameters last to first, then New's 4-byte result space; the trap pops the parameters. New's ISAType is a byte, which a Pascal frame keeps
   in the first (high-order) byte of its 2-byte slot (GUESS C161). a gets the parameters (proc, procInfo, isa; the descriptor), pop and
   result_at. CLASSIC_MM_ERR_SELECTOR for any other selector (NewFatRoutineDescriptor, SaveMixedModeState, RestoreMixedModeState). */
enum { CLASSIC_MM_TRAP_NEW = 0, CLASSIC_MM_TRAP_DISPOSE = 1 };
enum classic_mm_status classic_mm_trap_args(cfm_rd_read read, void *ctx, unsigned selector, uint32_t sp, struct classic_mm_args *out);

/* Calls the Darling function of the AppearanceLib import `which` (CLASSIC_MM_APPEARANCE_FIRST or later) with the narrowed parameters of its frame
   (struct classic_mm_args.args) and returns its result as the 32-bit value that goes in the result space. The wrapper is generated
   (classic_appearance_imports.h, included here and nowhere else: it defines the thunk pools); the caller leaves the engine around the call. */
struct classic_glue_env;
uint32_t classic_mm_appearance_call(enum classic_mm_import which, const struct classic_glue_env *env, const uint32_t *args);

/* The same for a NavigationLib import (CLASSIC_MM_NAVIGATION_FIRST or later), served by classic_nav.c; the pointers in args are guest addresses. */
uint32_t classic_mm_navigation_call(enum classic_mm_import which, const struct classic_glue_env *env, const uint32_t *args);

/* One line for a refusal, to print before the run ends */
const char *classic_mm_message(enum classic_mm_status status);

#endif
