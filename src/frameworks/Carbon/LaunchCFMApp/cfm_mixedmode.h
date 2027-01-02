/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mixed Mode Manager of a PowerPC-only LaunchCFMApp: NewRoutineDescriptor, DisposeRoutineDescriptor and
   CallUniversalProc as "Inside Macintosh: PowerPC System Software", chapter 2 (Mixed Mode Manager), specifies their
   contract. A 68K routine runs on the 68k engine (cfm_mm68k.h) when the host has one, through the table below; without one, or for a
   universal procedure pointer that is not a descriptor made here or a RoutineDescriptor record, the call fails with a status and a message
   instead of running.

   A routine descriptor here is the reverse thunk of cfm_upp.h: a Mach-O caller (Carbon, or CallUniversalProc below)
   can jump to it, and the PEF procedure behind it returns to that caller. The RoutineDescriptor record of
   MixedMode.h is not built, so an application that reads its fields or passes a static one made by
   BUILD_ROUTINE_DESCRIPTOR is not served (it fails in CallUniversalProc as "not a routine descriptor"). */
#ifndef CFM_MIXEDMODE_H
#define CFM_MIXEDMODE_H

#include "cfm_upp.h"

enum { CFM_ISA_M68K = 0, CFM_ISA_POWERPC = 1 };  /* kM68kISA, kPowerPCISA */
enum { CFM_MM_MAX_PARAMS = 13 };                  /* the parameters a ProcInfoType can describe */
enum { CFM_MM_REG_PARAMS = 6 };                   /* those of CallUniversalProc that are in registers, r5 to r10 */
enum { CFM_MM_CALL_PARAMS = 8 };                  /* those CallUniversalProc takes: what the routine gets in r3 to r10 (GUESS M4) */
enum { CFM_INVOKE_ARGS = 8 };                     /* the registers of a Mach-O call, r3 to r10: what a cfm_invoke passes */

enum cfm_mm_status {
	CFM_MM_OK,
	CFM_MM_ERR_M68K,            /* the ISA is 68K: nothing here can run it */
	CFM_MM_ERR_ISA,             /* an ISA that is neither */
	CFM_MM_ERR_CONVENTION,      /* a calling convention that is not stack based */
	CFM_MM_ERR_STACK_PARAMS,    /* CallUniversalProc with more parameters than it takes or its caller's frame gives */
	CFM_MM_ERR_NOT_DESCRIPTOR,  /* CallUniversalProc of a pointer that cfm_new_routine_descriptor did not return */
	CFM_MM_ERR_MEMORY,          /* no memory for the thunk */
};

/* A ProcInfoType, decoded (Figure 2-6 and "Procedure Information"): the 4 low bits are the calling convention, the
   next 2 the result size, then up to 13 parameters of 2 bits each, 0 meaning no parameter. Sizes are in bytes. */
struct cfm_procinfo {
	unsigned result_size;                 /* 0, 1, 2 or 4 */
	unsigned count;                       /* parameters before the first with size 0 */
	uint8_t size[CFM_MM_MAX_PARAMS];
	unsigned convention;                  /* the 4 low bits: CFM_CONV_PASCAL, CFM_CONV_C, CFM_CONV_REGISTER or CFM_CONV_THINK_C */
	uint8_t reg[CFM_MM_MAX_PARAMS];       /* register-based: the register of each parameter, as CFM_REG_* */
	unsigned result_reg;                  /* register-based: the register that holds the result, as CFM_REG_* */
};

/* The conventions of the 4 low bits of a ProcInfoType, and the register codes of a register-based one (D0 to D3 are 0 to 3, A0 to A3 are 4 to 7) */
enum { CFM_CONV_PASCAL = 0, CFM_CONV_C = 1, CFM_CONV_REGISTER = 2, CFM_CONV_THINK_C = 5 };
enum { CFM_REG_D0 = 0, CFM_REG_D1, CFM_REG_D2, CFM_REG_D3, CFM_REG_A0, CFM_REG_A1, CFM_REG_A2, CFM_REG_A3 };

/* Decodes procInfo. Only the stack-based conventions (Pascal 0, C 1, Think C 5) describe a PowerPC routine; any other
   is CFM_MM_ERR_CONVENTION (register-based and dispatched routines describe 68K registers, GUESS M2). */
enum cfm_mm_status cfm_procinfo_decode(uint32_t proc_info, struct cfm_procinfo *out);

/* A one-line description of a failure, for the launcher to print before it exits */
const char *cfm_mm_message(enum cfm_mm_status status);

/* The 68K side of Mixed Mode, which the 68K engine serves (cfm_mm68k.h) and the bridge reaches through this table, so that the core
   links with no engine. NULL in an environment that has no engine: a 68K routine is then refused as before. */
struct cfm_mm68k_ops {
	void *ctx;
	/* Makes the descriptor of the 68K routine at proc (a routine descriptor a PowerPC caller can call directly or give to
	   CallUniversalProc, and a 68K caller can call). Nonzero on success. */
	int (*new_descriptor)(void *ctx, uint32_t proc, uint32_t proc_info, uint32_t *descriptor);
	/* Whether upp is a descriptor of a 68K routine, one this table made or a RoutineDescriptor record of a 68K routine */
	int (*is_68k)(void *ctx, uint32_t upp);
	/* Records the procedure information of the thunk of a PowerPC routine (NewRoutineDescriptor with kPowerPCISA), which 68K code that calls
	   the thunk needs to find the parameters. Nonzero on success. */
	int (*note_powerpc)(void *ctx, uint32_t thunk, uint32_t vector, uint32_t proc_info);
	/* Optional: NewRoutineDescriptor with kPowerPCISA, for an engine that cannot run the thunk a PowerPC program gets: the descriptor, which
	   68K code can call. Nonzero on success. */
	int (*new_powerpc_descriptor)(void *ctx, uint32_t vector, uint32_t proc_info, uint32_t *descriptor);
	/* Runs the 68K routine upp stands for with the parameters args (as CallUniversalProc passes them, r5 to r10) described by
	   proc_info; stores the result in *result. Returns NULL, or the message that says why it could not. */
	const char *(*call)(void *ctx, uint32_t upp, uint32_t proc_info, const uint32_t *args, uint32_t *result);
	/* Whether the vertical retrace task at task was installed by 68K code (VInstall or SlotVInstall as a trap): its routine is 68K code, as
	   the book has every procedure pointer that no descriptor stands for. */
	int (*is_68k_task)(void *ctx, uint32_t task);
	/* Runs the 68K code at proc (not a descriptor: a bare address) with the parameters of proc_info, as call does */
	const char *(*call_code)(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, uint32_t *result);
	/* The direct call of a thunk that made: r3 to r9 are the parameters and r10 the number of the descriptor (cfm_mm68k.h) */
	const char *(*call_direct)(void *ctx, const uint32_t regs[CFM_INVOKE_ARGS], uint32_t *result);
};

/* The RoutineDescriptor record of MixedMode.h (Multiversal MixedMode.yaml: RoutineDescriptor, RoutineRecord; MIXED_MODE_TRAP 0xAAFE;
   "Inside Macintosh: PowerPC System Software", Mixed Mode Manager): a 12-byte header whose routineCount (at 10) is one less than the
   number of RoutineRecords, then records of 20 bytes. */
enum {
	CFM_RD_TRAP_WORD = 0xAAFE,                  /* goMixedModeTrap: the first word */
	CFM_RD_HEADER = 12, CFM_RD_RECORD = 20,
	CFM_RD_COUNT_AT = 10,
	CFM_RD_RECORD_PROCINFO = 0, CFM_RD_RECORD_ISA = 5, CFM_RD_RECORD_FLAGS = 6, CFM_RD_RECORD_PROC = 8,
	CFM_RD_FLAG_NEEDS_PREPARING = 0x02,         /* routineFlags: kFragmentNeedsPreparing, procDescriptor is a PEF container that has to be prepared (GetMemFragment) and whose main symbol is the routine */
	CFM_RD_FLAG_PROC_IS_RELATIVE = 0x01,        /* routineFlags: kProcDescriptorIsRelative, procDescriptor is an offset from the descriptor (PPC System Software, Routine Flags) */
	CFM_RD_MAX_RECORDS = 8,                     /* the records looked at; the rest are ignored */
};

/* One RoutineRecord: procInfo, ISA, routineFlags (2 bytes) and procDescriptor, as the record holds them */
struct cfm_rd_record {
	uint32_t proc, proc_info, flags;
	uint8_t isa;
};

/* Reads size (1, 2 or 4) bytes at addr, big-endian, into *value. Zero when the address cannot be read. */
typedef int (*cfm_rd_read)(void *ctx, uint32_t addr, unsigned size, uint32_t *value);

/* The parameters of a call that 68K code made with a stack-based convention (Pascal, C or Think C), read through read: args_at is the first
   byte above the return address that the call pushed. Pascal: the parameters last to first (a byte in the first byte of its 2-byte slot, a
   word, a long), the first the farthest, so *pop (the bytes the callee removes) is their total and a function's result space is at
   args_at + *pop; args has info->count entries; C and Think C: longs, the first nearest, narrowed to their sizes, *pop 0. Zero when a read fails; the callers of both
   sides (classic_mm_collect_args, cfm_mm68k.c call_powerpc) share it. */
int cfm_mm_read_stack_args(cfm_rd_read read, void *ctx, uint32_t args_at, const struct cfm_procinfo *info, uint32_t *args,
	uint32_t *pop);

/* The record n (from 0) of the RoutineDescriptor at upp, whatever its ISA, in *out: 1; 0 when n is past the last record or the eighth;
   -1 when upp is not a descriptor (first word not 0xAAFE) or a read fails. */
int cfm_rd_nth(cfm_rd_read read, void *ctx, uint32_t upp, unsigned n, struct cfm_rd_record *out);

/* Parses the RoutineDescriptor record at upp (its first word is 0xAAFE) and stores in *out the LAST record of the ISA want_isa or, when
   none has it, the FIRST record of a known ISA (kM68kISA or kPowerPCISA); a record of another ISA is skipped. Zero when upp is not a
   record, a read fails or no record has a known ISA. */
int cfm_rd_parse(cfm_rd_read read, void *ctx, uint32_t upp, uint32_t want_isa, struct cfm_rd_record *out);

/* The address that the procDescriptor of record r of the descriptor at upp stands for: with the kProcDescriptorIsRelative flag it is an offset
   from the start of the descriptor, otherwise an absolute address (PPC System Software, Routine Flags). Every reader of a record that goes on to
   run its routine takes the address from here. */
uint32_t cfm_rd_proc_address(uint32_t upp, const struct cfm_rd_record *r);

/* The length of the PEF container that starts at address at: the end of the last of its sections (the loader section is a section too), or
   of the section header table when that is later. 0 when the bytes at at are not a container header (the tags "Joy!" "peff") or a read
   fails. A static descriptor that needs preparing (CFM_RD_FLAG_NEEDS_PREPARING) holds a container whose length is nowhere else. */
uint32_t cfm_pef_container_length(cfm_rd_read read, void *ctx, uint32_t at);

/* NewRoutineDescriptor(proc, procInfo, isa): a NULL proc gives NULL (before anything else is checked, as the book orders it). Otherwise stores the descriptor, a reverse thunk
   for the transition vector at proc, in *descriptor; one per vector, so nothing is allocated twice and
   DisposeRoutineDescriptor has nothing to free. A procInfo that does not decode is refused here, not at the first
   call. */
enum cfm_mm_status cfm_new_routine_descriptor(struct cfm_upp *u, uint32_t proc, uint32_t proc_info, uint32_t isa,
	uint32_t *descriptor);

/* Runs the code at code with args as the parameters of a Mach-O call (r3 to r10) and returns r3. The launcher
   casts and calls; a test records. Every slot is passed, the unused ones 0. */
typedef uint32_t (*cfm_invoke)(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS]);

/* CallUniversalProc(proc, procInfo, ...), with the first `available` parameters of the routine in args: CFM_MM_REG_PARAMS from the
   registers, or CFM_MM_CALL_PARAMS when the caller's stack is known too. proc must be a descriptor of u, and a proc_info that describes
   more parameters than that fails with CFM_MM_ERR_STACK_PARAMS. *result is the routine's r3 narrowed to the result size (0 for none),
   zero-extended (GUESS M3). */
enum cfm_mm_status cfm_call_universal(struct cfm_upp *u, cfm_invoke invoke, void *ctx, uint32_t proc,
	uint32_t proc_info, const uint32_t *args, unsigned available, uint32_t *result);

/* The same for code of the process, which needs no descriptor: a function of Darling that a call gave to the program, such as the default
   send procedure of a scripting component (GUESS M14) */
enum cfm_mm_status cfm_call_native(cfm_invoke invoke, void *ctx, uint32_t code, uint32_t proc_info, const uint32_t *args,
	unsigned available, uint32_t *result);

#endif
