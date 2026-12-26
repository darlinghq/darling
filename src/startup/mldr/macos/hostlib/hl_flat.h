/* SPDX-License-Identifier: GPL-3.0-only */
/* The flat marshaller of the hostlib bridge: binds a function of an emu_hl_library table only if the bridge can carry
 * it (int32 result, 32-bit integers, byte buffers with a length, one-value out pointers, structs of 1-, 2- and 4-byte
 * integers) and calls it with guest pointers translated into the guest window. Portable C: no FEX or Dolphin header. */
#ifndef HL_FLAT_H
#define HL_FLAT_H
#include "../../emu/emu_hostlib.h"

#define HL_E_TOO_BIG (-5) /* DH_E_TOO_BIG: a string longer than HL_STR_MAX - 1 */
#define HL_E_FAULT (-8) /* DH_E_FAULT: a guest pointer the bridge refused; the CPU flags are never touched */
#define HL_ACC_R 1
#define HL_ACC_W 2
#define HL_MAX_ARGS 8
#define HL_STR_MAX 4096
#define HL_X64_REGS 6
#define HL_PPC_BUFS 4 /* swapped copies of ppc values per call, and the bytes of each */
#define HL_PPC_MAX 256

/* Guest memory is [base, base + size). check, when set, says whether the host range may be accessed (gmem_check). */
struct hl_win {
	uint8_t *base;
	uint64_t size;
	int (*check)(const void *host, uint64_t len, int acc);
};

enum hl_pkind { HL_P_INT_S, HL_P_INT_U, HL_P_BUF, HL_P_STR, HL_P_ONE, HL_P_REC };

struct hl_param {
	uint8_t kind, acc, len_arg; /* len_arg: the index of the uint32 length of a BUF */
	uint16_t size;              /* the bytes behind a ONE or REC pointer */
};

struct hl_bound {
	unsigned nargs;
	uint8_t abi;
	const struct emu_hl_library *lib; /* ppc swaps by its field tables */
	uint16_t type[HL_MAX_ARGS];       /* the struct behind a REC */
	struct hl_param p[HL_MAX_ARGS];
};

/* Index of function name in lib->funcs (sorted by name), or -1. */
int hl_find(const struct emu_hl_library *lib, const char *name);

/* Checks function fi of lib for guest ABI abi and fills *out. 0, or -1 with "name: reason" in err. */
int hl_bind(const struct emu_hl_library *lib, size_t fi, int abi, struct hl_bound *out, char *err, size_t errlen);

/* The host address of guest [g, g + len), or NULL: overflow, outside the window, or refused by w->check. Never dies. */
void *hl_g2h(const struct hl_win *w, uint64_t g, uint64_t len, int acc);

/* Reads n words from an i386 stack frame (the first argument is at esp + 4). 0, or -1 if the stack is unreadable. */
int hl_read_i386(const struct hl_win *w, uint32_t esp, unsigned n, uint64_t *args);

/* Translates args (guest values, pointers whole) by b and calls fn: the int32 result, or HL_E_FAULT. */
int32_t hl_call(const struct hl_bound *b, void *fn, const struct hl_win *w, const uint64_t *args);
int32_t hl_i386_call(const struct hl_bound *b, void *fn, const struct hl_win *w, uint32_t esp);

/* How one guest ABI hands over its arguments and takes the result. frame is the engine's register file (or, for i386,
 * the stack pointer); a new guest ABI adds one ops entry. An arm64 reader (x0-x7) also needs a darwin_arm64 layout
 * column at bind, as emu_hl_abi has none. A read that fails (an unreadable stack) returns -1. */
struct hl_abi_ops {
	int abi;
	int (*read_arg32)(const struct hl_win *w, const void *frame, unsigned i, uint32_t *out);
	int (*read_arg_ptr)(const struct hl_win *w, const void *frame, unsigned i, uint64_t *out);
	void (*set_result)(void *frame, int32_t r);
};

struct hl_i386_frame { uint32_t esp, eax; };
/* rcx is not read (the syscall instruction clobbers it: arg 4 is r10); it is here so a test can plant a decoy. The
 * result is zero-extended into rax, as a 32-bit register write is. Arguments 7 and 8 are at rsp + 8 and rsp + 16:
 * rsp points at the return address when the stub traps. */
struct hl_x64_frame { uint64_t rdi, rsi, rdx, rcx, r8, r9, r10, rax, rsp; };
struct hl_ppc_frame { uint32_t r[11]; }; /* r[3]..r[10] are the arguments, r[3] the result */
extern const struct hl_abi_ops hl_abi_i386, hl_abi_x86_64, hl_abi_ppc32;

/* Reads b's arguments through ops, calls fn and stores the result in the frame: hl_call, with the frame as input. */
int32_t hl_dispatch(const struct hl_bound *b, void *fn, const struct hl_win *w, const struct hl_abi_ops *ops,
	void *frame);
#endif
