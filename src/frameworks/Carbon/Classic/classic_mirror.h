/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory mirror (plan task M3s, plan section 3 "Low memory seen from ppc"): Carbon state that apps read and write
   from low memory by address, kept in step around every trap the glue serves.

     MemErr 0x220, ResErr 0xA60   before a call, a value the 68k stored is pushed to Carbon (LMSetMemErr, LMSetResErr), so
                                   Carbon's value after the call is the 68k's unless the call set it; after the call,
                                   Carbon's MemError and ResError are written to low memory. So `clr.w MemErr; _TickCount; tst.w MemErr` reads 0, and a call that
                                   fails again after the clear shows the error again.
     CurMap 0xA5A (CurResFile),
     ResLoad 0xA5E, TheZone 0x118  likewise: a value the 68k changed since the last sync is pushed to Carbon (UseResFile,
                                   SetResLoad, SetZone) and Carbon's value is written back after.

   L4a's trap dispatcher calls classic_mirror_call instead of classic_glue_find and the glue function: that is the hook point.
   A nested call (Carbon running a 68k callback that traps again) syncs again, and each level leaves low memory equal to
   Carbon. A callback that stores one of these globals directly and returns to Carbon is seen by `after`, which finds low
   memory different from what `before` left and pushes the stored value to Carbon instead of overwriting it. */
#ifndef CLASSIC_MIRROR_H
#define CLASSIC_MIRROR_H

#include "classic_carbon.h"
#include "classic_glue.h"
#include "classic_reshandle.h"
#include "classic_zone.h"
#include "classic_grafport.h"
#include "classic_lm.h"
#include "classic_mem.h"
#include "classic_menus_record.h"

struct classic_mirror {
	const struct classic_carbon *carbon;
	struct classic_lm *lm;
	struct classic_mem *mem;
	struct classic_grafport *qd;
	/* What low memory held when it was last synchronised: a different value now is the 68k's write. */
	int16_t cur_map, mem_err, res_err;
	uint8_t res_load;
	uint32_t the_zone;
	/* the Menu Manager's records (classic_menus.c): run around the traps classic_menus_trap names; NULL where there are none */
	void (*menus_before)(void);
	void (*menus_after)(void);
	/* the classic screen's block and the windows' buffers (classic_windows.c): run before and after every trap; NULL where there is no screen */
	void (*screen_before)(void);
	void (*screen_after)(void);
	/* the font of the dialogs, which a program sets in low memory (classic_init.c): run before every trap; NULL where there are no dialogs */
	void (*dialog_font_before)(void);
};

/* Writes Carbon's state to low memory (the launch state). TheZone is mem's. */
void classic_mirror_init(struct classic_mirror *m, const struct classic_carbon *carbon, struct classic_lm *lm, struct classic_mem *mem);
void classic_mirror_attach_qd(struct classic_mirror *m, struct classic_grafport *qd);
void classic_mirror_before(struct classic_mirror *m);
void classic_mirror_after(struct classic_mirror *m);
/* The same, with screen 0 when the call is one that leaves the classic screen alone (classic_glue.screen_free): the screen's before and after
   hooks, each a pass over the whole screen, are not run. */
void classic_mirror_before_screen(struct classic_mirror *m, int screen);
void classic_mirror_after_screen(struct classic_mirror *m, int screen);

/* The glue for the trap word, run between before and after; NULL, with nothing run, when no Darling function serves it.
   Inline so classic_mirror.c links into LaunchCFMApp before the generated trap glue is linked. */
static inline const struct classic_glue *classic_mirror_call(struct classic_mirror *m, const struct classic_glue_env *env,
	uint16_t trap_word, struct classic_regs *regs)
{
	const struct classic_glue *g = m->mem->zone ? classic_glue_find24(trap_word) : NULL;
	const uint32_t d0 = cg_d(regs, 0), d2 = cg_d(regs, 2), args_at = cg_a(regs, 7) + 4;

	CLASSIC_ZONE_NOT_HELD();

	if (!g && m->mem->zone)
		g = classic_glue_find_selector(env, trap_word, d0, args_at, 1);
	if (!g)
		g = classic_glue_find(trap_word);
	if (!g)
		g = classic_glue_find_selector(env, trap_word, d0, args_at, 0);
	if (!g)
		return NULL;
	/* a trap may look at a resource or close its file: purged changes are written first, and the trap's own afterwards */
	if (classic_zone_warnings_pending())
		classic_reshandles_run_warnings(m->mem);
	int menus = m->menus_before != NULL && m->menus_after != NULL && classic_menus_trap(trap_word);

	classic_mirror_before_screen(m, !g->screen_free);
	if (menus)
		m->menus_before();
	if (env->host_leave)
		env->host_leave(env->call_ctx);
	g->fn(env, regs);
	if (env->host_enter)
		env->host_enter(env->call_ctx);
	if (menus)
		m->menus_after();
	classic_mirror_after_screen(m, !g->screen_free);
	/* QUIRK (GUESS C66): D1 does not survive a Toolbox trap (Inside Macintosh volume I, Using Assembly Language: the registers D0-D2, A0-A1 are not
	   preserved), and a program that builds an index in a data register from a word, as one of Apple's glue routines for bit tests does, finds
	   the register's high half clean after a trap; Darling leaves it clean, not as the program last had it. D2 keeps the value the program had:
	   a widely linked C runtime start-up keeps a resource type in D2 across _GetResource and then looks that type up in the resource map
	   itself (third-party start-up code inspected for diagnosis; inference tier). Test: tests/m68k-classic/regs1, tests/m68k-classic/topmap1. */
	if (trap_word & 0x0800u) {
		cg_set_d(regs, 1, 0);
		cg_set_d(regs, 2, d2);
	}
	if (classic_zone_warnings_pending())
		classic_reshandles_run_warnings(m->mem);
	return g;
}

#endif
