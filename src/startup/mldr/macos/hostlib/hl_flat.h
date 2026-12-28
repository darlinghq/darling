/* SPDX-License-Identifier: GPL-3.0-only */
/* The flat marshaller of the hostlib bridge: binds a function of an emu_hl_library table only if the bridge can carry
 * it (int32 result, 32-bit integers, byte buffers with a length, one-value out pointers, structs of 1-, 2- and 4-byte
 * integers) and calls it with guest pointers translated into the guest window. Portable C: no FEX or Dolphin header. */
#ifndef HL_FLAT_H
#define HL_FLAT_H
#include "hl_host.h"

#define HL_E_LIMIT (-4) /* DH_E_LIMIT: more array elements than the copy buffer holds */
#define HL_E_TOO_BIG (-5) /* DH_E_TOO_BIG: a string longer than HL_STR_MAX - 1 */
#define HL_E_FAULT (-8) /* DH_E_FAULT: a guest pointer the bridge refused; the CPU flags are never touched */
#define HL_MAX_ARGS 8
#define HL_STR_MAX 4096
#define HL_X64_REGS 6
#define HL_COPY_BUFS 4 /* stack copies of ONE and REC values per call, and the bytes of each */
#define HL_COPY_MAX 256

enum hl_pkind { HL_P_INT_S, HL_P_INT_U, HL_P_BUF, HL_P_STR, HL_P_ONE, HL_P_REC, HL_P_RECS /* a counted array of REC elements, IN only */ };

struct hl_param {
	uint8_t kind, acc, len_arg; /* len_arg: the index of the uint32 length of a BUF, or count of RECS */
	uint16_t size;              /* the bytes behind a ONE or REC pointer, or of one RECS element */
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

/* Reads n words from an i386 stack frame (the first argument is at esp + 4). 0, or -1 if the stack is unreadable. */
int hl_read_i386(uint32_t esp, unsigned n, uint64_t *args);

/* Translates args (guest values, pointers whole) by b and calls fn: the int32 result, or HL_E_FAULT. */
int32_t hl_call(const struct hl_bound *b, void *fn, const uint64_t *args);
int32_t hl_i386_call(const struct hl_bound *b, void *fn, uint32_t esp);

struct hl_i386_frame { uint32_t esp, eax; };
/* rcx is not read (the syscall instruction clobbers it: arg 4 is r10); it is here so a test can plant a decoy. The
 * result is zero-extended into rax, as a 32-bit register write is. Arguments 7 and 8 are at rsp + 8 and rsp + 16:
 * rsp points at the return address when the stub traps. */
struct hl_x64_frame { uint64_t rdi, rsi, rdx, rcx, r8, r9, r10, rax, rsp; };
struct hl_ppc_frame { uint32_t r[11]; }; /* r[3]..r[10] are the arguments, r[3] the result */
extern const struct hl_engine_ops hl_abi_i386, hl_abi_x86_64, hl_abi_ppc32;

/* Reads b's arguments through the engine registered for b's guest arch (hl_register_engine), calls fn and stores the
 * result in the frame: hl_call, with the frame as input. No engine registered: HL_E_FAULT, and the frame is not
 * touched (H5 refuses a host that binds a guest arch with no engine, at load). A new guest arch (an a64_host engine,
 * A9) also needs an EMU_HL_ABI_* value in upstream's emu_hostlib.h (an upstream file edit), the bind ABI whitelist
 * in hl_flat.c (hl_bind), a darwin_arm64 layout column, and an arm64 stub body in hostlib-stubgen.py. */
int32_t hl_dispatch(const struct hl_bound *b, void *fn, void *frame);
#endif
