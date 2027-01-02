/* SPDX-License-Identifier: GPL-3.0-only */
/* Calling a CFM-68K routine from the host seam of LaunchCFMApp on the 68k engine (libdarling-m68k.so, emu_m68k.h).
   A routine is reached through its transition vector {code, A5} (Mac OS Runtime Architectures, pp. 9-7, 9-12) and takes
   the C convention of pp. 5-4 to 5-7 (condensed in src/libpef/CFM68K.md section 3). Plain C on uint32 guest addresses. */
#ifndef CFM_M68K_H
#define CFM_M68K_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_host.h"
#include "emu_m68k.h"

struct cfm_bridge_env;

enum cfm_m68k_status {
	CFM_M68K_OK = 0,
	CFM_M68K_ERR_MODEL,   /* CFM-68K needs a 68020 or later (p. 3-10): the model is a 68000 or a 68010 */
	CFM_M68K_ERR_MEMORY,  /* the host could not map the engine's region */
	CFM_M68K_ERR_PROTECT, /* the host could not protect the guard page, the stubs or the vector table */
	CFM_M68K_ERR_CREATE,  /* the engine would not be created; the engine may say why on stderr. Also what a host with a guest base (guest_base != 0) gets when
	                          its reserve is under 4 GiB or the caller's stubs end past 4 GiB: that check comes before the ones of CFM_M68K_ERR_ADDRESS, and
	                          in that case nothing is printed, the status is all there is */
	CFM_M68K_ERR_ARGS,    /* more than CFM_M68K_MAX_ARGS arguments */
	CFM_M68K_ERR_FAULT,   /* the routine, or the read of its vector, accessed memory that is not mapped or accessible */
	CFM_M68K_ERR_EXCEPTION,  /* the routine raised a 68k exception (a divide by zero, an A-line trap, ...): value is the vector */
	CFM_M68K_ERR_NATIVE,  /* the routine called an unregistered native stub */
	CFM_M68K_ERR_HALT,    /* the routine executed STOP and nothing can wake it */
	CFM_M68K_ERR_STOPPED, /* a serve hook ended the run: text says why */
	CFM_M68K_ERR_EVENT,   /* an event that a run with no budget cannot give */
	CFM_M68K_ERR_DISPATCH, /* an imported native stub failed to dispatch or returned an error (m68k-classic C4) */
	CFM_M68K_ERR_DEPTH,   /* CFM_M68K_MAX_DEPTH runs are under way already */
	CFM_M68K_ERR_CPU_HALTED, /* the routine halted the CPU with a double bus fault: nothing runs after that */
	CFM_M68K_ERR_ADDRESS, /* an address the open cannot use (the caller's low memory or stubs, or the host's map): address and value are it, detail says why.
	                          Every host gets it for low memory (range, below 0x10000, alignment), for stubs (below 0x10000, alignment) and for a map of the host's
	                          that is not a page or ends at 4 GiB. Only two refusals differ: a host with a guest base gets CFM_M68K_ERR_CREATE for a reserve
	                          under 4 GiB and for stubs that end past 4 GiB; a host with none (the bridged one) gets this code for stubs that end past 4 GiB too */
};

#define CFM_M68K_MAX_ARGS 16u
#define CFM_M68K_MAX_DEPTH 8u  /* nested runs: a 68k routine that calls PowerPC code that calls 68k code ... */
#define CFM_M68K_MAX_RESULT_BYTES 32u

enum cfm_m68k_kind {
	CFM_M68K_KIND_INT = 0,
	CFM_M68K_KIND_FLOAT = 1,
	CFM_M68K_KIND_DOUBLE = 2,
	CFM_M68K_KIND_AGGREGATE = 3,
	CFM_M68K_KIND_EXTENDED = 4
};

enum cfm_m68k_convention { CFM_M68K_CONV_C = 0, CFM_M68K_CONV_PASCAL = 1 };

enum cfm_m68k_result_kind {
	CFM_M68K_RES_NONE = 0,
	CFM_M68K_RES_D0 = 1,
	CFM_M68K_RES_HIDDEN = 2,
	CFM_M68K_RES_STACK = 3
};

struct cfm_m68k_slot_desc {
	const char *name, *type;
	uint8_t kind;
	uint16_t offset, slot_size, value_offset, value_size, by_pointer;
};

struct cfm_m68k_import_desc {
	const char *name;
	uint16_t first_slot, nslots, arg_bytes, callee_pops;
	uint8_t variadic, convention, result;
	uint16_t result_size, result_offset, result_slot_size, result_value_offset, result_by_pointer;
	uint32_t callback_mask;
};

struct cfm_m68k_import_table {
	const struct cfm_m68k_slot_desc *slots;
	size_t nslots;
	const struct cfm_m68k_import_desc *imports;
	size_t nimports;
};

struct cfm_m68k_arg {
	uint8_t kind, by_pointer;
	uint16_t size;
	uint32_t scalar;
	uint64_t f64;
	uint8_t bytes[CFM_M68K_MAX_RESULT_BYTES];
};

struct cfm_m68k_result {
	uint32_t scalar;
	uint64_t f64;
	uint8_t bytes[CFM_M68K_MAX_RESULT_BYTES];
	uint16_t size;
};

/* What a failure was about. address is the faulting address (FAULT) or the pc of the STOP (HALT); value the size of the
   access with M68K_FAULT_WRITE (FAULT), the vector (EXCEPTION), the stub number (NATIVE, DISPATCH), the model (MODEL, CREATE)
   or the event (EVENT); pc is where the routine was when the run ended, for an exception the pc that its frame holds. */
struct cfm_m68k_error {
	enum cfm_m68k_status status;
	uint32_t pc, address, value;
	char text[200];  /* for CFM_M68K_ERR_STOPPED: the sentence the serve hook gave */
	const char *library, *symbol;
	char library_buf[64], symbol_buf[64], detail[128];
};

typedef enum cfm_m68k_status (*cfm_m68k_dispatch_fn)(void *ctx,
	const char *library, const char *symbol, uint32_t target,
	const struct cfm_m68k_arg *args, unsigned nargs,
	uint32_t sp_after_args, uint32_t hidden_ptr,
	struct cfm_m68k_result *out, struct cfm_m68k_error *err);

struct cfm_m68k_stub_entry;

/* The stubs below this number are the exceptions: the vector table (VBR) sends vector n, 2 to 255, to stub n, which the engine
   reports as a native call of that number. Native routines are numbered from here. */
#define CFM_M68K_FIRST_NATIVE 256u

/* The registers of a 68k thread, in host byte order: what a serve hook (below) reads and changes, and what cfm_m68k_exec starts
   from and returns. The floating-point registers are not carried: a run starts with them zero, keeps its own while a hook serves it, and
   what it leaves in them is lost when it returns. */
struct cfm_m68k_cpu {
	uint32_t d[8], a[8], pc;
	uint16_t sr;
};

struct cfm_m68k;

/* What serves the 68k code's calls of the host: an exception (stub below CFM_M68K_FIRST_NATIVE, the vector number) or a native routine
   (the stub itself) ran, and cpu holds the registers at that moment (pc is the one after the ILLEGAL of the stub: for an exception
   it is the address of the vector's stub, the frame of the exception being on the stack). The hook may change cpu and returns
   CFM_M68K_SERVE_RESUME to go on from it, or CFM_M68K_SERVE_STOP, with *why a one-line message, to end the run. A hook that
   takes sr from supervisor to user mode leaves the supervisor's stack pointer in a[7], as an RTE would: the program's own A7
   comes from its USP, which a hook does not see. It may call cfm_m68k_exec: a nested run on the stack below the one in use. */
enum { CFM_M68K_SERVE_RESUME = 0, CFM_M68K_SERVE_STOP = 1 };
struct cfm_m68k_hooks {
	void *ctx;
	int (*serve)(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why);
};

/* One engine and the guest memory it works in, one region the host maps, from the lowest address: a guard page that
   nothing may touch, the stack, the low-memory block, the stub page (read-only, all ILLEGAL, stub 0 the RETURN stub), a
   read-only page holding the VBR vector table and the vector-entry trampoline, and the register page. */
struct cfm_m68k {
	m68k_ctx *ctx;
	const struct cfm_host *host;
	uint32_t model;
	uint8_t *region;         /* the region as the engine uses it: aligned to CFM_M68K_REGION_ALIGN, region_length long */
	uint8_t *region_map;     /* what host->map gave, and region_map_length its length: what host->unmap gets back (the region lies inside) */
	uint32_t region_map_length;
	uint32_t region_address, region_length, stubs, nstubs, vectors, entry, regs, stack_top;
	struct cfm_m68k_hooks hooks;
	int halted;               /* a run ended with POLL: the CPU is halted by a double bus fault, and the MMU it left is the context's, so no run
	                             is started or goes on after it */
	uint32_t halted_pc;       /* the pc of that halt, for the message of every later refusal */
	unsigned depth;           /* the runs in progress: 0 outside cfm_m68k_exec and cfm_m68k_call */
	uint32_t serving_sp[CFM_M68K_MAX_DEPTH];  /* A7 of each run, as of its last stop for a stub */
	struct cfm_m68k_stub_entry *import_stubs;  /* stubs of CFM-68K imports, from CFM_M68K_FIRST_NATIVE: refused on an engine with a serve hook */
	size_t nimport_stubs, cap_import_stubs;
	const struct cfm_m68k_import_table *extra_imports;
	const struct cfm_bridge_env *bridge_env;
	cfm_m68k_dispatch_fn dispatch;
	void *dispatch_ctx;
	int probe_pipe[2];
	int probe_pipe_open;
};

/* Where the engine's memory comes from. lowmem is the guest address of the M68K_LOWMEM_SIZE bytes that stand for the addresses
   below 64 KiB, and 0 gives the engine a block of its own. stubs and nstubs are the page of ILLEGAL words that the native routines
   are (the engine's contract, emu_m68k.h), with nstubs above CFM_M68K_FIRST_NATIVE; 0 gives it a page of its own with 32768. A page of the
   caller's is filled with ILLEGAL here and must stay mapped and unwritten by the guest. */
struct cfm_m68k_config {
	uint32_t model, stack_size, lowmem, stubs, nstubs;
	uint8_t *stubs_host;  /* the host address of the page at stubs; NULL for the one that host gives it (cfm_host.guest_base) */
};
enum cfm_m68k_status cfm_m68k_open_config(struct cfm_m68k *m, const struct cfm_host *host, const struct cfm_m68k_config *config,
	struct cfm_m68k_error *err);

/* Creates the engine for CPU model (M68K_MODEL_*) with a stack of stack_size bytes (a nonzero multiple of
   CFM_PAGE_SIZE). A 68000 or 68010 is refused, before anything is mapped, with CFM_M68K_ERR_MODEL. */
enum cfm_m68k_status cfm_m68k_open(struct cfm_m68k *m, const struct cfm_host *host, uint32_t model, uint32_t stack_size,
	struct cfm_m68k_error *err);

/* Destroys the engine and gives the region back to the host (if it can), and detaches m from cfm_m68k_host_call if it was
   the engine behind it. Safe on an m that cfm_m68k_open failed on, and on one that is closed already. */
void cfm_m68k_close(struct cfm_m68k *m);

/* Runs the CFM-68K routine whose transition vector is at tvect, until it returns, and stores D0 in *d0.
   - The frame is the C convention's: the arguments (nargs 32-bit words) pushed right to left, then result_ptr when nonzero,
     then the RETURN stub's address. Every call starts from a fresh stack.
   - SR is 0x2000 (supervisor mode), and VBR points at a read-only table sending every exception to a stub, so a divide by
     zero or a trap ends the call with CFM_M68K_ERR_EXCEPTION and the vector.
   - A1 is tvect + 4 (pp. 2-13, 5-8); the entry trampoline reads A5 and the routine address under the engine's fault guard.
   - Not reentrant: a call from a native routine that this call serves is not supported. PowerPC-to-68k calls are served by cfm_mm68k; Mixed Mode for a CFM-68K application runs on the classic image (task C6). */
enum cfm_m68k_status cfm_m68k_call(struct cfm_m68k *m, uint32_t tvect, const uint32_t *args, unsigned nargs,
	uint32_t result_ptr, uint32_t *d0, struct cfm_m68k_error *err);

/* Runs the 68k code at cpu->pc with the registers of cpu until it returns to the RETURN stub (the return address that a caller
   pushes is cfm_m68k_return_address), and stores the registers then in *cpu. cpu->sr must be 0x2000 (supervisor mode) and
   cpu->a[7] the stack to use: cfm_m68k_stack(m) gives it. Calls of native routines and exceptions go to m->hooks.serve, which
   may call this again (a nested run, on the stack below the one in use); without a hook they end the run as cfm_m68k_call's
   errors say. At most CFM_M68K_MAX_DEPTH runs at once. */
enum cfm_m68k_status cfm_m68k_exec(struct cfm_m68k *m, struct cfm_m68k_cpu *cpu, struct cfm_m68k_error *err);
/* The stack pointer a new run starts from: the top of the stack outside any run, the stack pointer of the run in progress
   as of its last stop for a stub inside one */
uint32_t cfm_m68k_stack(const struct cfm_m68k *m);
/* The address a routine returns to when its caller is the host: stub 0 */
uint32_t cfm_m68k_return_address(const struct cfm_m68k *m);
/* The address of native routine n (n at least CFM_M68K_FIRST_NATIVE): its stub */
uint32_t cfm_m68k_native_address(const struct cfm_m68k *m, uint32_t n);

/* The one-line description of e, written like snprintf. */
int cfm_m68k_error_message(const struct cfm_m68k_error *e, char *buf, size_t cap);

/* Registers a dispatch callback, bridge env or supplemental import marshal table and allocates native stubs. */
void cfm_m68k_set_dispatch(struct cfm_m68k *m, cfm_m68k_dispatch_fn fn, void *ctx);
void cfm_m68k_set_bridge_env(struct cfm_m68k *m, const struct cfm_bridge_env *env);
void cfm_m68k_set_imports(struct cfm_m68k *m, const struct cfm_m68k_import_table *table);
enum cfm_m68k_stub_status cfm_m68k_alloc_stub(struct cfm_m68k *m, const char *library, const char *symbol,
	uint32_t target, const struct cfm_bridge_routine *routine, uint32_t *stub_out);

/* cfm_host.m68k_stub callback dispatching to the engine attached via cfm_m68k_attach. */
enum cfm_m68k_stub_status cfm_m68k_host_stub(void *ctx, const char *library, const char *symbol,
	uint32_t target, const struct cfm_bridge_routine *routine, uint32_t *stub_out);

/* Safely reads/writes [addr, addr + len) in guest address space, returning CFM_M68K_ERR_FAULT on bad addresses.
   What it reaches: the engine's own stack (below the top of its stack) and, for any other address outside the region, the guest's memory as a
   HOST POINTER: it probes the page and copies through the address itself, so it is right only where a guest address is a host address (a
   PowerPC guest, the engine in the process). Where guest memory is a window (a host test), such a range is not reached: the caller uses the
   host pointer that its own map gave. The register page and the read-only tables of the region are not reached at all (ERR_FAULT); use
   the host pointer of the region, m->region + (address - m->region_address). */
enum cfm_m68k_status cfm_m68k_read_guest(struct cfm_m68k *m, uint32_t addr, void *dst, uint32_t len,
	struct cfm_m68k_error *err);
enum cfm_m68k_status cfm_m68k_write_guest(struct cfm_m68k *m, uint32_t addr, const void *src, uint32_t len,
	struct cfm_m68k_error *err);

/* Makes m the single-arch 68k engine (sets runs_m68k, m68k_ctx, m68k_call, m68k_call0, m68k_stub). */
void cfm_m68k_attach(struct cfm_m68k *m, struct cfm_host *host);

/* Attaches m as the 68k execution side of a dual-architecture host (leaves runs_m68k == 0). */
void cfm_m68k_attach_dual(struct cfm_host *host, struct cfm_m68k *m);

/* cfm_host.m68k_call for a CFM-68K fragment: ctx is struct cfm_m68k *, tvect gets arg, and D0 comes back.
   A failure or missing/closed engine prints to stderr and exits with status 1. */
uint32_t cfm_m68k_host_call(void *ctx, uint32_t tvect, uint32_t arg);

/* cfm_host.m68k_call0: the routine at tvect (a termination routine, IM PPCSoftware-63: void (void); a main, GUESS L3) is entered
   with no argument on the stack, only the return address, and D0 comes back. Fails as cfm_m68k_host_call does. */
uint32_t cfm_m68k_host_call0(void *ctx, uint32_t tvect);

#endif
