/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Gestalt environment of a 68k process (plan task T9): the answers a Mac of the configured CPU model and
   System version gives, instead of Darling's own Gestalt, and SysEnvirons built on them.

   Sources: Inside Macintosh: Operating System Utilities, Gestalt Manager (selectors, response values, SysEnvRec and
   its result codes); Executor (MIT) for the values it documents; GUESS.tsv C27 to C37 and C48, C49 for every choice they leave open. */
#ifndef CLASSIC_GESTALT_H
#define CLASSIC_GESTALT_H

#include <stdint.h>

#include "classic_image.h"

/* Set to 1 when task A1 serves Appearance by name. CFM-68K processes then see Mac OS 8.1 ('sysv' $0810) with 'appr' and
   'apvr'; until then they see System 7.6.1 without Appearance, like classic 68k apps, because 8.1 without Appearance is
   a combination no real Mac had (plan 11.2). Task A1 deletes this macro and its branches rather than flipping it. */
#ifndef CLASSIC_APPEARANCE_SERVED
#define CLASSIC_APPEARANCE_SERVED 0
#endif

/* Sets the environment of this process: what Gestalt answers for the process kind (CLASSIC_KIND_CODE or
   CLASSIC_KIND_CFM68K) on this CPU model. CLASSIC_ERR_ARG for a PowerPC kind (LaunchCFMApp's processes use Darling's
   Gestalt as it is) and for a model the table does not know. Until it succeeds, both calls below report an error. */
enum classic_status classic_gestalt_init(enum classic_kind kind, enum classic_model model);

/* Gestalt: the selectors of the classic environment answer from the table and every other selector answers
   gestaltUndefSelectorErr with response 0, as an Apple System without that manager does; nothing goes to Darling's Gestalt.
   These are the functions the generated glue calls (trap-status.tsv, `fn=`), so their types are the glue's. */
int16_t ClassicGestalt(int32_t selector, int32_t *response);

/* SysEnvirons: the record is written in guest byte order into the 16 bytes theWorld points at (host pointer). */
int16_t ClassicSysEnvirons(int16_t versionRequested, void *theWorld);

#endif
