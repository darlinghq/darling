/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_gestalt.h"

#include <string.h>

#define FOURCC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

/* gestaltProcessorType: gestalt68020 (3). Inside Macintosh: PowerPC System Software, "The 68LC040 Emulator", says that under the emulator
   Gestalt reports gestalt68020 for this selector (the emulator has no 68040 FPU or MMU and uses 68020 exception frames), which is what a
   PowerPC Mac's programs see. A program that refuses a processor below a 68020 passes. */
enum { PROCESSOR_68020 = 3 };

/* gestaltAppearanceAttr: bit 0, gestaltAppearanceExists, says the Appearance Manager is there; bit 1, gestaltAppearanceCompatMode, would
   say it is in the compatibility mode of Mac OS 8.0, which it is not (Appearance Manager, "Determining Whether the Appearance Manager Is
   Available"). A program of the classic Mac OS checks it before it opens a window and stops with a message when the bit is clear. Mac OS X does
   not answer this selector to a program of its own; the Appearance Manager is the one of HIToolbox, which a classic program uses. */
enum { APPEARANCE_EXISTS = 1 };

/* gestaltMachineType: gestaltPowerMacNewWorld (406). Apple's Gestalt Manager reference (Gestalt.h, "Machine Types") has all
   "New World" PowerPC Macs, from the iMac on, answer it; a program that refuses a machine it cannot identify passes. */
enum { MACHINE_POWER_MAC_NEW_WORLD = 406 };

static const struct cfm_gestalt_answer answers[] = {
	{ FOURCC('a', 'p', 'p', 'r'), APPEARANCE_EXISTS },
	{ FOURCC('m', 'a', 'c', 'h'), MACHINE_POWER_MAC_NEW_WORLD },
	{ FOURCC('p', 'r', 'o', 'c'), PROCESSOR_68020 },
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

		if (err != 0)
			refused++;
	}
	return refused;
}

int cfm_gestalt_imports_carbon(const struct pef_loader *l)
{
	uint32_t i;

	for (i = 0; i < l->library_count; i++) {
		struct pef_import_library lib;

		if (pef_loader_library(l, i, &lib) == PEF_OK && strcmp(lib.name, "CarbonLib") == 0)
			return 1;
	}
	return 0;
}
