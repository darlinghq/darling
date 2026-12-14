/* SPDX-License-Identifier: GPL-3.0-only */
/* The routines of a 68k application that Darling's Time Manager and Notification Manager call (plan task T2). Darling calls the
   routine pointer of a task as native code, through _MixedModeCallable (CarbonCore MixedModeCallable.h); for a 68k program that pointer is
   a 68k address. The launcher installs a converter that answers, for a routine the wrappers registered, the native function that runs
   it on the engine (T3's tm_fire, T5's nm_respond), and leaves any other pointer as it is (a thunk of the generated glue, a PEF vector).

   Sources: MixedModeCallable.h (the hook); Inside Macintosh: Processes, Time Manager 72 and Notification Manager (the routines). The
   choices are GUESS.tsv C120. */
#ifndef CLASSIC_CALLABLE_H
#define CLASSIC_CALLABLE_H

#include <stdint.h>

struct classic_glue_env;

/* Installs the converter (the hook is never removed: a service thread of Darling may call it for the life of the process). env must
   outlive the process; its is_68k_address, while the engine runs, says which addresses are the 68k program's. Called once, by the
   launcher, before the program runs. */
void classic_callable_install(const struct classic_glue_env *env);

/* Registers the 68k routine at proc, as the raw value the application gave (no address mask: a 24-bit address with flag bits is another
   key), as one that native runs. Registering it again with the same native is no change. Returns NULL, or the message that ends the run:
   a routine registered with two different natives (a Time Manager task and a Notification Manager response), or 64 distinct routines
   already. Any thread. */
const char *classic_callable_register(uint32_t proc, void *native);
/* The same, but a refusal ends the run: the message on stderr and exit(CLASSIC_EXIT_FAILURE) */
void classic_callable_register_or_end(uint32_t proc, void *native);

/* The engine's environment for a thread of Darling's (Timer's service thread), or NULL once the engine has ended; every call that returns it
   is paired with classic_callable_leave, and the engine's end waits for the pairs that are open. */
const struct classic_glue_env *classic_callable_enter(void);
void classic_callable_leave(void);
/* The engine is ending: no new enter succeeds, and this returns when the threads that hold the environment have left it. Called by classic_run
   after it let go of the engine, before the environment goes. */
void classic_callable_end(void);

#endif
