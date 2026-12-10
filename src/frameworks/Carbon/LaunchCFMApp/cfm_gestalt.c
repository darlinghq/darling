/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_gestalt.h"

#define FOURCC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

enum { GESTALT_DUP_SELECTOR_ERR = -5552 };

/* gestaltThreadMgrAttr: bit 0 the Thread Manager is present, bit 1 it matches a thread by its ID, bit 2 ThreadsLib is present (GUESS Y1) */
enum { THREAD_MGR_PRESENT = 1u << 0, THREAD_MGR_SPECIFIC_MATCH = 1u << 1, THREAD_MGR_LIBRARY = 1u << 2 };

/* gestaltNativeCPUtype: gestaltCPUG4 (GUESS Y2) */
enum { CPU_G4 = 0x010C };

static const struct cfm_gestalt_answer answers[] = {
	{ FOURCC('t', 'h', 'd', 's'), THREAD_MGR_PRESENT | THREAD_MGR_SPECIFIC_MATCH | THREAD_MGR_LIBRARY },
	{ FOURCC('c', 'p', 'u', 't'), CPU_G4 },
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
