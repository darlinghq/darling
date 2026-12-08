/* SPDX-License-Identifier: GPL-3.0-only */
/* What the glue tests share: a flat arena that stands for guest memory (guest address g is arena + g, so the
   host pointers the mock Darling functions receive and the guest addresses the 68k used differ by the arena's
   address, as they do not in the ppc guest), a register block, and a builder of the 68k stack frames the
   Pascal and register conventions produce. Plain C11. */
#ifndef GLUE_TEST_H
#define GLUE_TEST_H

#include "classic_glue.h"
#include "classic_test.h"

#define ARENA_SIZE 0x100000u
#define LOWMEM_AT 0x20000u    /* the guest address of the low-memory block: not the 0x10000 where a translation bug would hide */
#define STACK_TOP 0x80000u
#define RET_ADDR 0x00345678u  /* a return address the glue must hand back in pc */
#define PB_AT 0x60000u

static uint8_t arena[ARENA_SIZE];
static const struct classic_glue_env env = { arena, LOWMEM_AT };

static inline uint8_t *gm(uint32_t guest) { return arena + guest; }
static inline uint8_t *lowmem(uint32_t addr) { return arena + LOWMEM_AT + addr; }

/* A stopped thread: A7 at the top of the stack. Frames are built downwards with push16 and push32. */
struct thread {
	struct classic_regs r;
	uint32_t sp;
};

static inline void thread_init(struct thread *t)
{
	memset(t, 0, sizeof *t);
	memset(arena + 0x70000, 0xEE, 0x10000);  /* stack garbage: a read of a slot nobody wrote shows */
	t->sp = STACK_TOP;
}

static inline void push16(struct thread *t, uint16_t v) { t->sp -= 2; classic_put16(gm(t->sp), v); }
static inline void push32(struct thread *t, uint32_t v) { t->sp -= 4; classic_put32(gm(t->sp), v); }

/* The call: the return address is on top and A7 points at it, as the dispatcher leaves them at a native stub. */
static inline void thread_call(struct thread *t)
{
	push32(t, RET_ADDR);
	cg_set_a(&t->r, 7, t->sp);
}

/* Runs the glue for the trap word. */
static inline const struct classic_glue *run_trap(struct thread *t, uint16_t word)
{
	const struct classic_glue *g = classic_glue_find(word);

	if (g)
		g->fn(&env, &t->r);
	return g;
}

static inline uint32_t pc_of(const struct thread *t) { return classic_get32((const uint8_t *)&t->r.pc); }

#endif
