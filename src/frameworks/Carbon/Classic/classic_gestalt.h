/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Gestalt environment of a 68k process (plan task T9): the answers a Mac of the configured CPU model and
   System version gives, instead of Darling's own Gestalt, and SysEnvirons built on them.

   Sources: Inside Macintosh: Operating System Utilities, Gestalt Manager (selectors, response values, SysEnvRec and
   its result codes); Executor (MIT) for the values it documents; GUESS.tsv C27 to C37 and C48, C49 for every choice they leave open. */
#ifndef CLASSIC_GESTALT_H
#define CLASSIC_GESTALT_H

#include <stdint.h>

#include "classic_glue.h"
#include "classic_image.h"

/* Sets the environment of this process: what Gestalt answers for the process kind (CLASSIC_KIND_CODE or
   CLASSIC_KIND_CFM68K) on this CPU model. CLASSIC_ERR_ARG for a PowerPC kind (LaunchCFMApp's processes use Darling's
   Gestalt as it is) and for a model the table does not know. Until it succeeds, both calls below report an error. */
enum classic_status classic_gestalt_init(enum classic_kind kind, enum classic_model model);

/* NewGestalt (task C5, GUESS C105): registers the 68k selector function behind the routine descriptor proc, whose procedure information
   is proc_info (the Pascal form of a SelectorFunctionUPP, OSErr (OSType, long *), is 0x3E0), for selector. env is the environment of the
   call that registers it: the engine that runs the function later. noErr; gestaltDupSelectorErr (-5552) when the table or an earlier
   registration answers the selector; memFullErr (-108) when the registry is full; paramErr for a NIL proc or an env without an engine; gestaltUnknownErr before
   classic_gestalt_init. The registry lives until classic_gestalt_init or classic_gestalt_reset. */
int16_t classic_gestalt_new(const struct classic_glue_env *env, uint32_t selector, uint32_t proc, uint32_t proc_info);

/* NewGestalt and ReplaceGestalt as the traps $A3AD and $A5AD make them, for a 68k program (selector in D0, the address of the selector function
   in A0; ReplaceGestalt gives the old function's address in A0): the function is entered with the selector in D0 and returns the response
   in A0 and the OSErr in D0 (Inside Macintosh: Operating System Utilities, Gestalt Manager). Results as classic_gestalt_new; *old is the
   previous function's address (0 for a selector of the table). The function runs through env->call68k_regs. */
int16_t classic_gestalt_new_reg(const struct classic_glue_env *env, uint32_t selector, uint32_t proc);
int16_t classic_gestalt_replace(const struct classic_glue_env *env, uint32_t selector, uint32_t proc, uint32_t *old);

/* Forgets every registered selector function: each holds an engine of the launch that is ending */
void classic_gestalt_reset(void);

/* Gestalt: the selectors of the classic environment answer from the table or from a registered selector function (which runs on the
   engine, its OSErr is the answer and its response is 0 on an error), and every other selector answers
   gestaltUndefSelectorErr with response 0, as an Apple System without that manager does; nothing goes to Darling's Gestalt.
   These are the functions the generated glue calls (trap-status.tsv, `fn=`), so their types are the glue's. */
int16_t ClassicGestalt(int32_t selector, int32_t *response);

/* SysEnvirons: the record is written in guest byte order into the 16 bytes theWorld points at (host pointer). */
int16_t ClassicSysEnvirons(int16_t versionRequested, void *theWorld);

#endif
