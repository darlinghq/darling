/* SPDX-License-Identifier: GPL-3.0-only */
/* What the generated trap glue (tools/classic-gen/glue.py, plan task G2) runs on: the register block of a stopped 68k
   thread, the 68k stack, and the translation between guest addresses and the host pointers the Darling functions take.

   Plain C11. Everything the 68k wrote is big-endian; classic_be.h does the loads, which are plain loads on the ppc
   slice and byte swaps on a little-endian host, so the glue is host-testable. */
#ifndef CLASSIC_GLUE_H
#define CLASSIC_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "classic_be.h"

/* The glue's view of the engine's register block, struct m68k_regs in src/startup/mldr/emu/m68k/emu_m68k.h (engine
   PR #3265): the same layout, asserted below with the same offsets. It is duplicated here because the engine is not in
   this branch's base; unify the two when it lands on master. Fields are in guest byte order: read them with cg_d and
   cg_a, never directly. */
struct classic_regs {
	uint32_t d[8];
	uint32_t a[8];
	uint32_t pc;
	uint16_t sr;
	uint16_t pending;
	uint32_t usp, ssp, vbr;
	uint8_t fp[8][12];
	uint32_t fpcr, fpsr, fpiar;
	uint32_t trace_address;
};
_Static_assert(offsetof(struct classic_regs, a) == 32 && offsetof(struct classic_regs, pc) == 64
	&& offsetof(struct classic_regs, sr) == 68 && offsetof(struct classic_regs, pending) == 70 && offsetof(struct classic_regs, usp) == 72
	&& offsetof(struct classic_regs, ssp) == 76 && offsetof(struct classic_regs, vbr) == 80
	&& offsetof(struct classic_regs, fp) == 84 && offsetof(struct classic_regs, fpcr) == 180
	&& offsetof(struct classic_regs, fpiar) == 188 && offsetof(struct classic_regs, trace_address) == 192
	&& sizeof(struct classic_regs) == 196,
	"struct classic_regs must match struct m68k_regs (emu_m68k.h)");

/* The low-memory block the 68k sees below this address (CLASSIC_LOWMEM_SIZE in classic_image.h, M68K_LOWMEM_SIZE). */
#define CLASSIC_GLUE_LOWMEM_SIZE 0x10000u

/* A block of memory that a call of 68k code (a callback of a Toolbox routine) passes by address: the argument is the guest address of
   a copy that the 68k code can reach (below 16 MiB with 24-bit addressing, where the host's own address would be cut), and the copy
   is written back to host when the call ends unless it is read-only. */
struct classic_cb_buf {
	unsigned arg;     /* the index of the argument that holds the address */
	void *host;       /* the block as the native routine passed it */
	uint32_t size;
	uint8_t read_only;
};

struct classic_glue_env {
	/* The host address of guest address 0: NULL in the ppc guest, where a guest address is a host address. */
	uint8_t *base;
	/* The guest address of the 64 KiB block that stands for the addresses below 0x10000. */
	uint32_t lowmem;
	/* The mask of the CPU's address bits when the application runs with 24-bit addressing (0x00FFFFFF), else 0: a pointer
	   argument keeps the flag bits of its high byte there (a program dereferences a locked handle and passes the result),
	   and the Toolbox ignores them (Inside Macintosh volume II, Memory Manager, "Master Pointers"; Operating System
	   Utilities, StripAddress). */
	uint32_t addr_mask;
	/* Runs the 68k routine at proc, which a Toolbox routine called through a procedure pointer the application gave (classic_callback.h): the
	   parameters args are described by the Mixed Mode procInfo, and bufs are the blocks among them that are passed by address. It stores
	   the result in *result and returns NULL, or says why the routine could not run. NULL where there is no 68k engine to call. */
	const char *(*call68k)(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
		unsigned nbufs, uint32_t *result);
	/* Optional: a resource of the program's own file as the program gets it, which is what the routine that the program put in the Resource
	   Manager's check-load vector makes of it (a program that keeps its resources packed): 1 with the bytes (in the program's zone, locked, valid
	   while the program runs; *handle, if not NULL, is the program's handle of it), 0 when there is no such routine or the resource is not there, and the caller reads the resource itself. */
	int (*checked_resource)(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *size, uint32_t *handle);
	/* Optional: call68k for an interrupt-level routine (a VBL task): from a thread that is not the engine's, it waits until no context that runs
	   68k code has the interrupt mask of its SR set, then calls go(go_ctx) (NULL: always) and returns without running the routine when that
	   says 0, else runs it with mask 1. */
	const char *(*call68k_irq)(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
		unsigned nbufs, uint32_t *result, int (*go)(void *go_ctx), void *go_ctx);
	/* Optional: whether the guest address is in memory of the 68k program that no native code can be in (the image's regions, a loaded code
	   segment, the zone of a 24-bit program). Takes the engine lock, so any thread may ask; NULL where there is no engine. */
	int (*is_68k_address)(void *ctx, uint32_t address);
	/* Optional: what native code can call for proc when proc is a routine of a PowerPC fragment the 68k program loaded (its transition vector,
	   or a routine descriptor with a PowerPC record), else NULL. Takes the engine lock, so any thread may ask. */
	void *(*powerpc_callable)(void *ctx, uint32_t proc);
	void *call_ctx;
	/* Optional: around the call of a Toolbox function that a trap makes (classic_mirror_call), so that the thread that runs the 68k engine lets
	   go of it while the function runs, and a Toolbox thread can call a 68k routine back meanwhile. Both are passed call_ctx. */
	void (*host_leave)(void *ctx);
	void (*host_enter)(void *ctx);
	/* Optional: whether the calling thread is the one that has the engine now (host_enter would do nothing, and host_leave would let go of it) */
	int (*host_held)(void *ctx);
	/* Optional: reads size bytes (1, 2 or 4, big-endian) of guest memory at address into *value and returns 1, or returns 0 when any of them is
	   not mapped, instead of faulting. Passed the environment itself as ctx. A pointer the Toolbox finds in a record of the program, rather than
	   one the program passes, may be stale: memory the program has given to something else. NULL where there is no engine. */
	int (*read_guest)(void *ctx, uint32_t address, unsigned size, uint32_t *value);
};

static inline uint8_t *cg_host(const struct classic_glue_env *e, uint32_t guest)
{
	return (uint8_t *)((uintptr_t)e->base + guest);
}

static inline uint32_t cg_guest(const struct classic_glue_env *e, const void *host)
{
	return host ? (uint32_t)((uintptr_t)host - (uintptr_t)e->base) : 0;
}

/* Whether size bytes at the host address have a guest address: they are within 4 GiB above the base (0 with no base). The window is smaller, so this
   is a bound and not a proof, and a block on the host's stack or heap of a 64-bit host is far from it, so that cg_guest would cut its address to an
   unrelated guest address. In a 32-bit host every pointer is within reach. */
static inline int cg_reaches(const struct classic_glue_env *e, const void *host, uint32_t size)
{
	return (uintptr_t)host >= (uintptr_t)e->base && (uintptr_t)host - (uintptr_t)e->base <= (uintptr_t)UINT32_MAX - size + 1u;
}

/* The block of a handle of the program, a host pointer to its 4-byte master pointer: the master pointer is a guest address (its flag bits, with
   24-bit addressing, are not part of it), NULL for an empty handle. The host's own pointer is not there: it is twice the size. */
static inline uint8_t *cg_handle_data(const struct classic_glue_env *e, const void *handle)
{
	uint32_t at = classic_get32((const uint8_t *)handle);

	if (e->addr_mask)
		at &= e->addr_mask;
	return at != 0 ? cg_host(e, at) : NULL;
}

/* The code of a definition procedure of the program (a 'WDEF', 'CDEF', 'MDEF' or 'LDEF' resource) as the program's check-load vector (Resource Manager,
   trap $A0FC) makes it, for the program that keeps its resources packed: every load of a resource that 68k code is run from goes through the same path as
   GetResource, so the loader of a definition procedure asks here first. 1 with the 68k address of the code and the program's handle of the resource; 0
   when there is no routine in the vector or no such resource, and the loader reads the resource itself. */
static inline int classic_checked_code(const struct classic_glue_env *e, uint32_t type, int16_t id, uint32_t *code, uint32_t *handle)
{
	const uint8_t *bytes;
	uint32_t size;

	if (e == NULL || e->checked_resource == NULL || !e->checked_resource(e->call_ctx, type, id, &bytes, &size, handle))
		return 0;
	*code = cg_guest(e, bytes);
	return *code != 0;
}

/* Windows in the application's own storage (classic_windows.h): the table from the storage the application gave NewWindow to Darling's window.
   The number of entries is 0 for an application with none, so that cg_ptr skips the lookup. */
extern unsigned classic_alias_count;
/* The host address of guest address 0 (struct classic_glue_env.base) for the addresses that the records of windows hold, and the two directions */
extern uint8_t *classic_alias_base;
static inline void *classic_alias_host(uint32_t guest)
{
	return guest ? (void *)((uintptr_t)classic_alias_base + guest) : NULL;
}
static inline uint32_t classic_alias_guest(const void *host)
{
	return host ? (uint32_t)((uintptr_t)host - (uintptr_t)classic_alias_base) : 0;
}
void *classic_alias_add(void *storage, void *window);  /* registers, copies the window record to the storage; returns the storage (the window if there is
                                                          no storage or no window), or NULL when the table cannot grow */
void *classic_alias_add_dialog(void *storage, void *dialog);  /* the same for a dialog, whose record is the 170 bytes of a DialogRecord */
void classic_alias_remove(void *window);
void *classic_alias_window(const void *storage);   /* Darling's window of a storage, or NULL */
void *classic_alias_pointer(const void *host);      /* what a data pointer into a storage names: the window for the storage, the window's
                                                      portBits for its portBits; NULL for any other pointer */
void *classic_alias_storage(const void *window);   /* the storage of Darling's window, or NULL */
void classic_alias_sync(void);                       /* copies each window record to its storage */
/* What the application writes into its storage that reaches Darling's window: the fields it writes (windowKind and refCon, the two a program
   sets by assignment; GUESS WS1), applied by the functions of Darling's Window Manager that these two stand for. */
struct classic_alias_ops {
	void (*set_window_kind)(void *window, int16_t kind);
	void (*set_ref_con)(void *window, int32_t ref_con);
	/* the application stored a BitMap into the portBits of the storage (baseAddr, rowBytes, bounds as top, left, bottom, right) */
	bool (*set_port_bits)(void *window, uint32_t base, uint16_t row_bytes, const int16_t *bounds);
	/* the application stored a window definition function of its own in windowDefProc (own), or the one the window was made with again; field is
	   what it stored */
	void (*set_own_definition)(void *window, bool own, uint32_t field);
	/* the application wrote the port rectangle of the window's port into the storage, which is now in Darling's window record (was and now:
	   top, left, bottom, right) */
	void (*port_rect_changed)(void *window, const int16_t *was, const int16_t *now);
};
void classic_alias_set_ops(const struct classic_alias_ops *ops);
void classic_alias_before(void);                     /* before a trap: applies what the application wrote into a storage since the last copy */

/* The host pointer for a pointer the 68k passed: NIL stays NIL, and an address below 64 KiB (a low-memory global, which
   Carbon would fault on) goes to the block. Only for data pointers: never for a procedure pointer or an integer. */
static inline void *cg_ptr(const struct classic_glue_env *e, uint32_t guest)
{
	if (e->addr_mask) {
		/* -1 is a value, not an address ("in front of all windows", "the control's own action"): the mask would turn it into one */
		if (guest == 0xFFFFFFFFu)
			return (void *)(uintptr_t)guest;
		guest &= e->addr_mask;
	}
	if (guest == 0)
		return NULL;
	{
		void *host = cg_host(e, guest < CLASSIC_GLUE_LOWMEM_SIZE ? guest + e->lowmem : guest), *window;

		if (classic_alias_count && (window = classic_alias_pointer(host)) != NULL)
			return window;
		return host;
	}
}

static inline uint32_t cg_d(const struct classic_regs *r, unsigned n)
{
	return classic_get32((const uint8_t *)&r->d[n]);
}

static inline uint32_t cg_a(const struct classic_regs *r, unsigned n)
{
	return classic_get32((const uint8_t *)&r->a[n]);
}

static inline void cg_set_d(struct classic_regs *r, unsigned n, uint32_t v)
{
	classic_put32((uint8_t *)&r->d[n], v);
}

static inline void cg_set_a(struct classic_regs *r, unsigned n, uint32_t v)
{
	classic_put32((uint8_t *)&r->a[n], v);
}

/* The 68k stack: the host pointer to the return address, which is on top when a native stub runs. */
static inline uint8_t *cg_stack(const struct classic_glue_env *e, const struct classic_regs *r)
{
	return cg_host(e, cg_a(r, 7));
}

/* RTS: pc from the return address, then pop it and pop bytes of arguments (Pascal: the callee pops its arguments). */
static inline void cg_rts(const struct classic_glue_env *e, struct classic_regs *r, uint32_t pop)
{
	uint32_t sp = cg_a(r, 7);

	classic_put32((uint8_t *)&r->pc, classic_get32(cg_host(e, sp)));
	cg_set_a(r, 7, sp + 4 + pop);
}

/* The pointer fields of the parameter block (or record) pb, at the n byte offsets in offs: any of them that is
   below 64 KiB and not NIL is moved to the low-memory block for the call (after its flag byte is cleared, in 24-bit mode),
   and restored after, unless the call changed it.
   `saved` holds the original values between the two calls. A NULL pb is left alone. */
static inline void cg_pb_in(const struct classic_glue_env *e, void *pb, const uint8_t *offs, unsigned n, uint32_t *saved)
{
	unsigned i;

	for (i = 0; pb && i < n; i++) {
		uint32_t v = saved[i] = classic_get32((uint8_t *)pb + offs[i]);

		if (e->addr_mask)
			v &= e->addr_mask;
		if (v != 0 && v < CLASSIC_GLUE_LOWMEM_SIZE)
			v += e->lowmem;
		if (v != saved[i])
			classic_put32((uint8_t *)pb + offs[i], v);
	}
}

static inline void cg_pb_out(const struct classic_glue_env *e, void *pb, const uint8_t *offs, unsigned n, const uint32_t *saved)
{
	unsigned i;

	for (i = 0; pb && i < n; i++) {
		uint32_t v = saved[i];

		if (e->addr_mask)
			v &= e->addr_mask;
		if (v != 0 && v < CLASSIC_GLUE_LOWMEM_SIZE)
			v += e->lowmem;
		if (v != saved[i] && classic_get32((uint8_t *)pb + offs[i]) == v)
			classic_put32((uint8_t *)pb + offs[i], saved[i]);
	}
}

typedef void (*classic_glue_fn)(const struct classic_glue_env *env, struct classic_regs *regs);

/* One trap served by a Darling function. A trap word w selects the entry whose word matches in the bits of mask: the
   trap number and, for an OS trap, its flag bits (sys, clear, HFS, async), each flag combination being its own entry. */
struct classic_glue {
	const char *name;
	uint16_t word, mask;
	classic_glue_fn fn;
	/* 1 when the Darling function behind the trap is one of the classic layer's own (classic_*, Classic*), which works on the state
	   of a 68k launch (its Memory Manager, shadow ports, Event Manager): such a trap is served by the glue only in a 68k launch, not
	   for 68k routines inside a PowerPC application, whose memory and ports are Carbon's. */
	uint8_t own;
	/* A selector-dispatched trap (QDExtensions, the packages): word and mask are the dispatcher's, and the row is the one whose
	   selector matches. sel_loc: 0 not dispatched, 1 D0W, 2 D0L, 3 D0 under sel_mask, 4 the word and 5 the long on top of the stack
	   (sel_bytes of them, popped by the trap with its arguments); selector is compared under sel_mask. */
	uint8_t sel_loc, sel_bytes;
	uint32_t sel_mask, selector;
	/* 1 when the call does not draw and does not read or write the pixels of the screen or of a port (trap-status.tsv screen=none): the classic
	   screen's block is not compared with the program's writes before it, nor accepted after it, which each cost a pass over the whole screen. */
	uint8_t screen_free;
	/* 1 when the call only asks or converts (trap-status.tsv idle=neutral): a program that waits for something calls it too */
	uint8_t idle_neutral;
};

/* Generated: the entries, ended by an all-zero row, and their count. */
extern const struct classic_glue classic_glue_table[];
extern const size_t classic_glue_count;

/* Where a program links the glue without linking Carbon (tools/classic-gen --late-bind: LaunchCFMApp): the address of the Darling
   function called name, found in the frameworks the process has loaded. It never returns NULL: a name that is not found gives a
   routine that reports it and returns 0. */
void (*classic_glue_import(const char *name))(void);
/* The address of a data symbol of the frameworks called name (a CoreFoundation constant), or NULL */
void *classic_glue_import_data(const char *name);

/* Generated: the traps of an application with 24-bit addressing that differ from the 32-bit ones, which call functions that work on
   the application's own zone (trap-status.tsv fn24=). The mirror (classic_mirror.h) looks a trap up here first when the heap is a zone. */
extern const struct classic_glue classic_glue_table24[];
extern const size_t classic_glue_count24;
const struct classic_glue *classic_glue_find24(uint16_t trap_word);

/* The glue for the trap word the 68k executed, or NULL when no Darling function serves that trap and flag combination
   (the caller reports the trap by name: it exists but is not served). The trap dispatcher does not call this and the
   glue function itself: it calls classic_mirror_call (classic_mirror.h), which syncs the low-memory globals around them. */
const struct classic_glue *classic_glue_find(uint16_t trap_word);
/* The same for a selector-dispatched trap: the row of the dispatcher's word whose selector D0 (d0) or the top of the stack, at the guest
   address args_at just above the return address, holds. NULL when the word is not a dispatcher's or no served routine has that selector.
   table24: look in the 24-bit table. */
const struct classic_glue *classic_glue_find_selector(const struct classic_glue_env *env, uint16_t trap_word, uint32_t d0, uint32_t args_at,
	int table24);

/* Serves one trap with its glue for a caller that keeps the 68k registers as numbers (the engine's cpu state of Mixed Mode): d and a are
   the registers, args_at the guest address of the Pascal parameters (just above the trap's return address; for an OS trap the
   stack pointer). The results are stored in d and a, and *popped is the number of bytes of parameters the trap removed from the
   stack, so that the result slot of a Pascal trap is then on top of it. */
void classic_glue_serve(const struct classic_glue *g, const struct classic_glue_env *env, uint32_t d[8], uint32_t a[8], uint32_t args_at,
	uint32_t *popped);

#endif
