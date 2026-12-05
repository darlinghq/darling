#ifndef _MLDR_EMU_CALLBACK_FRAMES_H_
#define _MLDR_EMU_CALLBACK_FRAMES_H_

// Which guest callbacks a guest has left without returning from them, decided from its stack pointer.
// Kept free of the backend so that it can be tested on its own (tests/mldr/emu_bridge.c).

#include <stdbool.h>
#include <stdint.h>
#include "emu_bridge.h"

// A guest callback running nested in a host call on this thread, innermost first.
struct emu_callback_frame {
	// The guest's stack pointer in the host call: the callback's frames lie at least 16 bytes (the return
	// slot its entry pushes) below it, and a callback that returns leaves exactly this stack pointer.
	uint64_t caller_rsp;
	// The guest stack that holds caller_rsp, [stack_lo, stack_hi); stack_hi == 0 if the bridge does not
	// know it, and then same_stack below decides.
	uint64_t stack_lo, stack_hi;
	const struct emu_callback_frame* outer;
};

static inline bool emu_on_guest_stack(const struct emu_guest_stack* s, uint64_t sp)
{
	return s && !(s->flags & EMU_GUEST_SS_DISABLE) && sp > s->sp && sp - s->sp <= s->size;
}

// The outermost callback the guest has left, given its stack pointer `rsp` as a syscall starts, or NULL.
// A callback is left when rsp is at or above its host call's stack pointer on the same stack. rsp on
// another stack (a coroutine stack the callback switched to, a handler on the alternate stack `altstack`
// when the host call was not on it) means the callback is still running. same_stack(a, b) says whether
// b lies on the stack that holds a.
static inline const struct emu_callback_frame* emu_left_callback(const struct emu_callback_frame* top, uint64_t rsp,
	const struct emu_guest_stack* altstack, bool (*same_stack)(uint64_t a, uint64_t b))
{
	const struct emu_callback_frame* left = NULL;
	for (const struct emu_callback_frame* cb = top; cb && rsp >= cb->caller_rsp; cb = cb->outer) {
		bool same = cb->stack_hi ? (rsp >= cb->stack_lo && rsp < cb->stack_hi) : same_stack(cb->caller_rsp, rsp);
		if (!same || (emu_on_guest_stack(altstack, rsp) && !emu_on_guest_stack(altstack, cb->caller_rsp)))
			break;
		left = cb;
	}
	return left;
}

// A callback's dispatcher returned with the guest stack pointer `rsp`: the callback whose host call has
// that stack pointer is the one that returned (the ones nested in it were left), or NULL if none has.
static inline const struct emu_callback_frame* emu_returned_callback(const struct emu_callback_frame* top, uint64_t rsp)
{
	for (const struct emu_callback_frame* cb = top; cb; cb = cb->outer)
		if (cb->caller_rsp == rsp)
			return cb;
	return NULL;
}

#endif // _MLDR_EMU_CALLBACK_FRAMES_H_
