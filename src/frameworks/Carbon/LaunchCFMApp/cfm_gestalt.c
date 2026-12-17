/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_gestalt.h"

#define FOURCC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

enum { GESTALT_DUP_SELECTOR_ERR = -5552 };

/* gestaltNativeCPUtype: gestaltCPUG4 (GUESS Y2) */
enum { CPU_G4 = 0x010C };

/* gestaltProcessorType: gestalt68040, the highest of the documented values (GUESS Y3) */
enum { PROCESSOR_68040 = 5 };

/* gestaltAppearanceAttr: bit 0, gestaltAppearanceExists, says the Appearance Manager is there; bit 1, gestaltAppearanceCompatMode, would
   say it is in the compatibility mode of Mac OS 8.0, which it is not (Appearance Manager, "Determining Whether the Appearance Manager Is
   Available"). A program of the classic Mac OS checks it before it opens a window and stops with a message when the bit is clear. Mac OS X does
   not answer this selector to a program of its own; the Appearance Manager is the one of HIToolbox, which a classic program uses. */
enum { APPEARANCE_EXISTS = 1 };

static const struct cfm_gestalt_answer answers[] = {
	{ FOURCC('c', 'p', 'u', 't'), CPU_G4 },
	{ FOURCC('a', 'p', 'p', 'r'), APPEARANCE_EXISTS },
	{ FOURCC('p', 'r', 'o', 'c'), PROCESSOR_68040 },
};

const struct cfm_gestalt_answer *cfm_gestalt_answers(size_t *count)
{
	*count = sizeof answers / sizeof answers[0];
	return answers;
}

unsigned cfm_gestalt_install(cfm_gestalt_install_fn install)
{
	unsigned refused = 0;
	size_t i;

	for (i = 0; i < sizeof answers / sizeof answers[0]; i++) {
		int16_t err = install(answers[i].selector, answers[i].value);

		if (err != 0 && err != GESTALT_DUP_SELECTOR_ERR)
			refused++;
	}
	return refused;
}
