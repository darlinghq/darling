#ifndef _MLDR_EMU_DLSYM32_H_
#define _MLDR_EMU_DLSYM32_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "emu_bridge.h"

#ifndef DARLING_EMU_DLSYM_SYSCALL_BASE
#define DARLING_EMU_DLSYM_SYSCALL_BASE 0x44420000U
#endif
#ifndef DARLING_EMU_DLSYM_MAX_SLOTS
#define DARLING_EMU_DLSYM_MAX_SLOTS    2048U
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define EMU_DLSYM32_MAX_ARGS 32U

struct emu_aapcs64_ret { uint64_t x0; uint64_t d0_bits; };

struct emu_dlsym32_sig {
	const char* name;
	const char* sig;
};

// A host function that reads its own arguments off the guest stack (st->esp) and sets the guest-visible result in st
// (eax, edx and ret_flags, fpu_ret_bits); it returns 0 or a negative errno as emu_dlsym32_marshal_call does.
// `host_target` is the host function the guest resolved under the thunk's name; never NULL for a row that needs_host.
typedef int (*emu_dlsym32_thunk_fn)(struct emu_i386_state* st, void* host_target);

typedef uint32_t (*emu_dlsym32_wrap_fn_t)(void* host_sym, const char* sym_name, const char* sig);

struct emu_aapcs64_ret emu_aapcs64_invoke(const void* fn, const uint64_t gp_regs[8], const uint64_t fp_regs[8],
	const uint64_t* stack_args, size_t n_stack);
// The same call under the SysV x86_64 convention, which has 6 integer argument registers (gp_regs[6] and [7] are
// not used) and returns %rax and %xmm0 in x0 and d0_bits.
struct emu_aapcs64_ret emu_sysv64_invoke(const void* fn, const uint64_t gp_regs[8], const uint64_t fp_regs[8],
	const uint64_t* stack_args, size_t n_stack);

// The host's calling convention for the marshaller: how many integer and floating-point arguments go in registers.
#if defined(__x86_64__)
#define emu_host_invoke emu_sysv64_invoke
#define EMU_HOST_GP_ARG_REGS 6U
#else
#define emu_host_invoke emu_aapcs64_invoke
#define EMU_HOST_GP_ARG_REGS 8U
#endif
#define EMU_HOST_FP_ARG_REGS 8U
const char* emu_dlsym32_lookup_sig(const char* name);
const char* emu_dlsym32_gl_lookup_sig(const char* name);
struct emu_dlsym32_thunk;
// The thunk of a GL function that takes an array of pointers or a pointer to one (emu_dlsym32_gl_sigs.c); NULL if none.
const struct emu_dlsym32_thunk* emu_dlsym32_gl_thunk_find(const char* name);
// The thunk of a GL function for a big-endian guest (ppc): one for each function of the signature table that has
// pointer arguments, and the draws and glRenderMode (emu_dlsym32_gl_be.c); NULL for other guests
const struct emu_dlsym32_thunk* emu_dlsym32_gl_be_thunk_find(const char* name);
// The thunks of the functions that map buffer objects, for every 32-bit guest: a mapping above 4 GiB is given to the
// guest as a copy in its address space (emu_dlsym32_gl_map.c)
const struct emu_dlsym32_thunk* emu_dlsym32_gl_map_thunk_find(const char* name);
const struct emu_dlsym32_sig* emu_dlsym32_base_sigs(size_t* count);
const struct emu_dlsym32_sig* emu_dlsym32_gl_sigs(size_t* count);
bool emu_dlsym32_sig_valid(const char* sig);
int emu_dlsym32_marshal_call(const void* fn, const char* sym_name, const char* sig, struct emu_i386_state* st,
	emu_dlsym32_wrap_fn_t wrap_proc);
// The same, with the pointer arguments whose entry of host_ptrs (one per argument of sig) is not NULL passed as that
// host pointer instead: memory a thunk converted for the host
int emu_dlsym32_marshal_call_ptrs(const void* fn, const char* sym_name, const char* sig, struct emu_i386_state* st,
	emu_dlsym32_wrap_fn_t wrap_proc, void* const* host_ptrs);

// Wraps a resolved host symbol for an i386 guest: returns < 4 GiB data addresses directly (refusing >= 4 GiB
// STT_OBJECT/STT_COMMON/STT_TLS symbols with 0 and err_out), and wraps functions in < 4 GiB RX stubs (emu_stub32.h).
// A thunk name wins by name alone and gets sym_addr as host_target; a needs_host thunk with none is refused (0, err_out).
uint32_t emu_dlsym32_wrap(void* sym_addr, const char* sym_name, char* err_out, size_t err_cap);

struct emu_hl_library;
struct emu_hl_ann;
// Wraps host function `fn`, of type `fn_type` of a host-library description (emu_hostlib.h), in an i386 stub that calls
// it through emu_hostlib32_call. 0 on failure.
uint32_t emu_dlsym32_wrap_typed(void* fn, const char* name, const struct emu_hl_library* lib, uint16_t fn_type,
	const struct emu_hl_ann* anns, size_t nanns);
// The host function an i386 stub address calls; NULL if addr is not a stub.
void* emu_dlsym32_stub_target(uint32_t addr);

// What a stub slot calls, for a backend that converts its guest's calling convention into the i386 one the dispatcher
// reads (emu/ppc/emu_ppc_hostlib.c): a described function (hl_lib, hl_type), a function with a signature string
// (sig), or neither (a thunk, whose arguments are integers or pointers). false for a slot not in use.
struct emu_dlsym32_slot_info {
	// the function's name, which stays valid; empty for a function that has none
	const char* name;
	const struct emu_hl_library* hl_lib;
	uint16_t hl_type;
	const char* sig;
};
bool emu_dlsym32_slot_info(uint32_t slot, struct emu_dlsym32_slot_info* out);
// A guest copy of a host string, below 4 GiB; the same copy for the same contents. 0 or a negative errno.
int emu_dlsym32_intern_string(const char* s, uint32_t* out_addr);

// Copies the NUL-terminated guest string at `addr` into dst; -EFAULT for an unreadable or NULL one, -ENAMETOOLONG if it
// does not fit in `cap`.
int emu_dlsym32_copy_cstr(uint32_t addr, char* dst, size_t cap);

long emu_dlsym32_dispatch(uint32_t slot, struct emu_i386_state* state);

void emu_dlsym32_fork_lock(void);
void emu_dlsym32_fork_unlock(bool is_child);
void emu_dlsym32_fork_reset(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_DLSYM32_H_
