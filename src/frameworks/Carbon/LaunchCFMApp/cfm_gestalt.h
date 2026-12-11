/* SPDX-License-Identifier: GPL-3.0-only */
/* The Gestalt answers of a classic program that Carbon's table (the selectors of macOS 10.14) does not give: the Thread
   Manager and Open Transport, which a program of the PowerPC era checks for before it runs. They are installed
   for the process of the program (NewGestaltValue), so no other program sees them; every value is a row of GUESS.tsv
   (Y1 and Y2). */
#ifndef CFM_GESTALT_H
#define CFM_GESTALT_H

#include <stddef.h>
#include <stdint.h>

struct cfm_gestalt_answer {
	uint32_t selector;
	int32_t value;
};

/* NewGestaltValue of CarbonCore: noErr (0), or gestaltDupSelectorErr (-5552) for a selector the system answers itself */
typedef int16_t (*cfm_gestalt_install_fn)(uint32_t selector, int32_t value);

/* The answers, and their number. */
const struct cfm_gestalt_answer *cfm_gestalt_answers(size_t *count);

/* Installs all of them; the number that the system refused for another reason than an answer of its own (0 on success). */
unsigned cfm_gestalt_install(cfm_gestalt_install_fn install);

#endif
