/* SPDX-License-Identifier: GPL-3.0-only */
/* The Gestalt answers of a classic program that Carbon's table (the selectors of macOS 10.14) does not give: the 68k
   processor of the emulator, the machine type and the Appearance Manager. They are installed for the process of the program
   (SetGestaltValue), so no other program sees them. The PowerPC processor ('cput', 'ppcf') is Carbon's own answer. */
#ifndef CFM_GESTALT_H
#define CFM_GESTALT_H

#include <stddef.h>
#include <stdint.h>

#include "pef/pef.h"

/* 'sysv' of a PowerPC program that does not import CarbonLib: Mac OS 8.1 (GUESS Y3) */
enum { CFM_SYSV_SELECTOR = 0x73797376, CFM_SYSV_81 = 0x0810 };

struct cfm_gestalt_answer {
	uint32_t selector;
	int32_t value;
};

/* SetGestaltValue of CarbonCore: overrides the answer of the process, selector present or not; noErr (0), any other result is a refusal */
typedef int16_t (*cfm_gestalt_install_fn)(uint32_t selector, int32_t value);

/* The answers, and their number. */
const struct cfm_gestalt_answer *cfm_gestalt_answers(size_t *count);

/* Installs all of them; the number that the system refused (0 on success). */
unsigned cfm_gestalt_install(cfm_gestalt_install_fn install);

/* Nonzero if the loader imports a library named exactly "CarbonLib", weak or not. A CarbonLib reached only through another library is
   not seen (GUESS Y3). */
int cfm_gestalt_imports_carbon(const struct pef_loader *l);

#endif
