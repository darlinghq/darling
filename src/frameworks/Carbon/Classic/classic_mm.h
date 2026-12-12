/* SPDX-License-Identifier: GPL-3.0-only */
/* Mixed Mode on the classic image (plan task C6): what a universal procedure pointer (UPP) that a 68k program or Carbon calls
   stands for. A UPP that does not start with 0xAAFE is a classic 68k pointer and is code (RT 6-5, 6-6). One that does is a
   RoutineDescriptor (MixedMode.yaml, shared parser cfm_rd_parse); its 68k record's procDescriptor is either classic 68k code
   or the transition vector of a CFM-68K routine (RT 6-7, 6-8), entered with A1 = vector + 4 and the C convention (RT 2-13,
   5-4..5-7).

   Which of the two is decided by the registry of the data sections ("worlds") that a loader prepared (GUESS C84): a
   procDescriptor is a transition vector when it is even, lies inside a registered world and its second long equals that
   world's A5, the vector lying wholly in that world. With several 68k records (a fat CFM-68K plus classic 68k resource, RT 7-6)
   the one that is a vector is taken. Pure: memory is read through a callback, so no engine is needed to test it. */
#ifndef CLASSIC_MM_H
#define CLASSIC_MM_H

#include <stdint.h>

#include "../LaunchCFMApp/cfm_mixedmode.h"

enum classic_mm_status {
	CLASSIC_MM_OK,
	CLASSIC_MM_ERR_RECORD,         /* starts with 0xAAFE but is not a readable RoutineDescriptor */
	CLASSIC_MM_ERR_POWERPC,        /* no 68k record: a 68k caller cannot run a PowerPC routine here */
	CLASSIC_MM_ERR_AMBIGUOUS,      /* several 68k records, not exactly one a CFM-68K vector (the selector-dispatched form): not served */
	CLASSIC_MM_ERR_PROCINFO,       /* a procInfo that does not decode, or is register-based (not served for a JSR to a descriptor) */
	CLASSIC_MM_ERR_STACK,          /* the caller's arguments cannot be read */
	CLASSIC_MM_ERR_HALF_PREPARED,  /* procDescriptor inside a registered world, but the vector does not lie wholly in it, is unreadable or its second long is not that world's A5 */
};

/* What to run: pc, and for a transition vector A1 = vector + 4 and cframe = 1 (the callee takes the C convention whatever the caller's).
   proc_info is the procInfo of the record chosen, 0 for a pointer that is not a descriptor (a trap served for a JSR to a descriptor needs it) */
struct classic_mm_target {
	uint32_t pc;
	uint32_t a1;
	int cframe;
	uint32_t proc_info;
};

/* Registers the data section of a prepared CFM-68K fragment: [data_start, data_start + length) with its A5. Zero (and nothing
   registered) when length is 0, the range wraps past 4 GiB, overlaps a registered world or the table (CLASSIC_MM_MAX_WORLDS) is full. */
enum { CLASSIC_MM_MAX_WORLDS = 8 };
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
	uint32_t pop;         /* Pascal: the bytes of parameters the callee pops; C: 0 */
	int pascal;
};
enum classic_mm_status classic_mm_collect_args(cfm_rd_read read, void *ctx, uint32_t sp, uint32_t proc_info, struct classic_mm_args *out);

/* One line for a refusal, to print before the run ends */
const char *classic_mm_message(enum classic_mm_status status);

#endif
