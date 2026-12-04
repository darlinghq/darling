// A stand-in for libdarling-fexcore.so that has every entry point mldr's engine resolves, so that the engine
// loads it. Built with -DFAKE_RUN32 it also has the i386 entry point, which here only calls the syscall
// callback once with eax = 4 and returns what the callback returned plus the eax it left.
#include <stdbool.h>
#include "fex/fex_bridge.h"

uint32_t darling_fexcore_abi_version(void) { return FEX_BRIDGE_ABI_VERSION; }
int darling_fexcore_run_thread(struct fex_x86_64_state* s, fex_syscall_cb_t cb) { (void)s; (void)cb; return 0; }
int darling_fexcore_run_callback(struct fex_x86_64_state* s, fex_syscall_cb_t cb) { (void)s; (void)cb; return 0; }
void darling_fexcore_lock_before_fork(void) {}
void darling_fexcore_unlock_after_fork(bool child) { (void)child; }
void darling_fexcore_invalidate_code_range(uint64_t start, uint64_t length, bool restore_prot) { (void)start; (void)length; (void)restore_prot; }
int darling_fexcore_signal_preempt(int* sig, void* info, void* uc, uint64_t* mask) { (void)sig; (void)info; (void)uc; (void)mask; return 0; }
int darling_fexcore_signal_deliver(int sig, const void* info, void* uc, const struct fex_guest_sigaction* act,
	const struct fex_guest_stack* alt, uint64_t old) { (void)sig; (void)info; (void)uc; (void)act; (void)alt; (void)old; return 0; }
int darling_fexcore_signal_return(uint64_t* mask) { (void)mask; return 0; }

#ifdef FAKE_RUN32
int darling_fexcore_run_thread32(struct fex_i386_state* s, fex_syscall32_cb_t cb)
{
	s->eax = 4;
	long r = cb(s);
	return (int)(r + s->eax);
}
#endif
