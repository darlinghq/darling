/* SPDX-License-Identifier: GPL-3.0-only */
/* The 68K side of Mixed Mode in LaunchCFMApp: PowerPC code calls a 68K routine, and the 68K routine calls PowerPC code and the
   Toolbox, all on the 68k engine (libdarling-m68k.so, cfm_m68k.h) that shares the process's 32-bit address space and its big-endian
   memory with the PowerPC guest. "Inside Macintosh: PowerPC System Software" chapter 2 (Mixed Mode Manager) is the contract:
   NewRoutineDescriptor, CallUniversalProc, procedure information (conventions Pascal, C, Think C and register-based), the
   routine descriptor record and its 0xAAFE trap word. "Inside Macintosh: Operating System Utilities", Trap Manager, gives the A-line
   traps: the trap word, the two trap tables, the dispatcher's register and stack conventions, the auto-pop bit.

   The engine runs on the calling thread, inside the PowerPC call that reached it, and runs again nested when 68K code calls
   PowerPC code that calls 68K code (cfm_m68k.h, CFM_M68K_MAX_DEPTH). What 68K code does that the engine cannot is a stub:

     - an A-line trap word, which the engine takes as exception vector 10: the host reads the trap word, finds the routine in the trap
       tables of the classic layer (Classic/classic_toolbox.h), and either runs the Toolbox routine that serves it natively, with the
       trap's registers and stack mapped onto a PowerPC call (Classic/classic_trapcall.h), or enters the 68K code or the descriptor a
       program patched into the table (SetToolTrapAddress and its siblings);
     - a JSR or JMP to the address of a trap's stub (what GetTrapAddress gives), with the same meaning;
     - a JSR or JMP to a routine descriptor: a RoutineDescriptor record (its first word is the trap 0xAAFE), or a thunk made by
       NewRoutineDescriptor (cfm_upp.h: its first word is an A-line word too). A descriptor of 68K code is entered; one of PowerPC code
       switches to PowerPC with the parameters taken from the 68K stack or registers as its procedure information says. */
#ifndef CFM_MM68K_H
#define CFM_MM68K_H

#include "cfm_m68k.h"
#include "cfm_mixedmode.h"
#include "cfm_upp.h"

struct classic_tb;

/* Serves a trap of the classic layer for 68K code: the trap word, the 68K registers (the results go back in them), args_at the address
   of the lowest byte of the Pascal parameters (above the return address), *popped the bytes of parameters the trap removes from the
   stack. Returns 1, or 0 with a sentence in why (no such trap, one that is not served, a routine that is missing). */
typedef int (*cfm_mm68k_trap_fn)(void *ctx, uint16_t word, uint32_t d[8], uint32_t a[8], uint32_t args_at, uint32_t *popped,
	char *why, size_t cap);

struct cfm_mm68k_config {
	const struct cfm_host *host;
	struct cfm_upp *upp;               /* the PowerPC thunks */
	cfm_invoke call;                   /* runs PowerPC code as a Mach-O caller does (cfm_mixedmode.h) */
	void *call_ctx;
	/* The host address of the length bytes at a guest address, or NULL if they are not guest memory (cfm_bridge.h's guest). The
	   addresses below the low-memory block's size are served here from the block, whatever this says. */
	uint8_t *(*guest)(void *ctx, uint32_t address, uint32_t length);
	void *guest_ctx;
	uint32_t model;                    /* M68K_MODEL_*: a 68020 or later (cfm_m68k.h) */
	uint32_t lowmem;                   /* the guest address of the low-memory block both CPUs see, or 0 for one of the engine's own */
	uint32_t stubs, nstubs;            /* the page of native routine stubs of the caller's (cfm_m68k.h), or 0 */
	uint8_t *stubs_host;               /* its host address, or NULL where a guest address is a host address */
	struct classic_tb *tb;             /* the trap tables; NULL: no A-line trap is served */
	cfm_mm68k_trap_fn trap;            /* serves a trap natively; NULL: none */
	void *trap_ctx;
	/* LMGetResLoad and SetResLoad of the process, or NULL: the low-memory byte ResLoad (0x0A5E) then shows the first to 68K code, and a
	   byte that 68K code stores there is passed to the second */
	uint8_t (*res_load)(void);
	void (*set_res_load)(uint8_t load);
	/* Prepares the PowerPC fragment at a guest address and gives the transition vector of its main symbol, for a routine descriptor with
	   kFragmentNeedsPreparing that 68K code calls. NULL on success, or why not; NULL as the pointer: such descriptors are refused */
	const char *(*prepare)(void *ctx, uint32_t container, uint32_t *vector);
	void *prepare_ctx;
};

/* One descriptor made by NewRoutineDescriptor: the guest address of its thunk, the routine, its procedure information and its ISA */
struct cfm_mm68k_desc {
	uint32_t thunk, proc, proc_info;
	uint32_t isa;
	int needs_preparing;               /* proc is a PEF container (a static descriptor only) */
};

struct cfm_mm68k {
	struct cfm_mm68k_config config;
	struct cfm_m68k m;
	int open;                          /* the engine is created at the first 68K call, not before */
	struct cfm_codepool pool;
	struct cfm_mm68k_desc *desc;
	size_t count, capacity;
	uint32_t entry;                    /* the guest address of the bridge entry that the thunks of 68K routines jump to, 0 if none */
	uint32_t persist_d[8], persist_a[8];  /* D2 to D7 and A2 to A6 as the last top-level call left them */
	struct cfm_m68k_cpu serving[CFM_M68K_MAX_DEPTH];  /* the registers of each run as of its last stop for a stub */
	uint32_t *vbl_tasks;               /* the vertical retrace tasks that 68K code installed: their routine is 68K code */
	size_t vbl_count, vbl_capacity;
	char message[300];
	uint8_t res_load;                  /* the byte last put in the low memory for ResLoad */
	int broken;                        /* a run ended in an error: the engine's state is not trusted any more */
};

/* Sets up mm; the engine is created when 68K code is first called. Nonzero on success (the pool and the lock). */
int cfm_mm68k_init(struct cfm_mm68k *mm, const struct cfm_mm68k_config *config);
void cfm_mm68k_destroy(struct cfm_mm68k *mm);

/* The table the bridge (cfm_bridge.h's m68k) calls through */
void cfm_mm68k_ops(struct cfm_mm68k *mm, struct cfm_mm68k_ops *ops);

/* NewRoutineDescriptor(proc, procInfo, kM68kISA): the descriptor of the 68K routine at proc, made once for each pair. Nonzero on
   success; 0 if the memory for the thunk cannot be had, or the procedure information is not one that a 68K routine can have. */
int cfm_mm68k_new_descriptor(struct cfm_mm68k *mm, uint32_t proc, uint32_t proc_info, uint32_t *descriptor);

/* Records that the thunk of a PowerPC routine (NewRoutineDescriptor with kPowerPCISA) has this procedure information, which 68K code
   that calls it needs to find its parameters */
int cfm_mm68k_note_powerpc(struct cfm_mm68k *mm, uint32_t thunk, uint32_t vector, uint32_t proc_info);

/* Whether upp is a descriptor of 68K code: a thunk of cfm_mm68k_new_descriptor, or a RoutineDescriptor record with a 68K routine
   (a record with both kinds counts: a caller on PowerPC picks the PowerPC one, so this says whether upp is only 68K code) */
int cfm_mm68k_is_68k(struct cfm_mm68k *mm, uint32_t upp);

/* CallUniversalProc of upp, a 68K routine: args are the parameters in order (the first is args[0]), described by proc_info (the
   caller's; the descriptor's own is used when the caller's has no parameters); *result is the result narrowed to the result size.
   Returns NULL, or a sentence that says why the call could not be made. */
const char *cfm_mm68k_call(struct cfm_mm68k *mm, uint32_t upp, uint32_t proc_info, const uint32_t *args, uint32_t *result);

/* Runs the 68K code at proc (a bare address, not a descriptor) with the parameters described by proc_info; as cfm_mm68k_call otherwise */
const char *cfm_mm68k_call_code(struct cfm_mm68k *mm, uint32_t proc, uint32_t proc_info, const uint32_t *args, uint32_t *result);

/* Whether the vertical retrace task at task was installed by 68K code through VInstall or SlotVInstall, and not removed since */
int cfm_mm68k_owns_task(struct cfm_mm68k *mm, uint32_t task);

/* A call that reaches a thunk of cfm_mm68k_new_descriptor from PowerPC code (a direct call: r3 to r9 are the parameters and r10
   the number of the descriptor, which the thunk stores): the routine of the bridge, "MixedMode" "__call68k" in cfm_bridge.c */
const char *cfm_mm68k_call_direct(struct cfm_mm68k *mm, const uint32_t regs[CFM_INVOKE_ARGS], uint32_t *result);

/* The 4 bytes at a guest address, 68K memory in big-endian order; the engine's accessors, for tests */
uint32_t cfm_mm68k_read32(struct cfm_mm68k *mm, uint32_t address);
/* The guest address of the block that stands for the addresses below 64 KiB (0 if there is none yet): a data pointer the 68K code passes
   that lies below it is a low-memory global, which a PowerPC routine reaches in this block */
uint32_t cfm_mm68k_lowmem(const struct cfm_mm68k *mm);

#endif
