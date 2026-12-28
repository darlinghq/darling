/* SPDX-License-Identifier: GPL-3.0-only */
/* The Gestalt answers of a classic program (cfm_gestalt.c): the selectors and values that ssheven needs, and the way a system
   that answers a selector itself, or refuses one, is told apart. */
#include <string.h>

#include "cfm_gestalt.h"
#include "cfm_test.h"

enum { NO_ERR = 0, DUP_SELECTOR_ERR = -5552, PARAM_ERR = -50 };

static uint32_t installed_selector[8];
static int32_t installed_value[8];
static unsigned installed;
static int16_t result_for[8];

static int16_t record_install(uint32_t selector, int32_t value)
{
	unsigned i = installed++;

	installed_selector[i] = selector;
	installed_value[i] = value;
	return result_for[i];
}

static int32_t value_of(uint32_t selector, int *found)
{
	unsigned i;

	for (i = 0; i < installed; i++)
		if (installed_selector[i] == selector) {
			*found = 1;
			return installed_value[i];
		}
	*found = 0;
	return 0;
}

int main(void)
{
	size_t count;
	const struct cfm_gestalt_answer *a = cfm_gestalt_answers(&count);
	int found;

	CHECK("three answers", count == 3 && a != NULL);

	memset(result_for, 0, sizeof result_for);
	installed = 0;
	CHECK("all accepted: nothing refused", cfm_gestalt_install(record_install) == 0 && installed == 3);

	/* 'cput', 'thds', 'otan' and 'otvr' are Gestalt.cpp's */
	CHECK("'thds' is not installed here", value_of(0x74686473u, &found) == 0 && !found);
	CHECK("'cput' is not installed here", value_of(0x63707574u, &found) == 0 && !found);
	CHECK("'appr' says the Appearance Manager exists (gestaltAppearanceExists only)", value_of(0x61707072u, &found) == 1 && found);
	CHECK("'mach' is gestaltPowerMacNewWorld", value_of(0x6D616368u, &found) == 406 && found);
	CHECK("'proc' is gestalt68020, as under the 68LC040 emulator (Inside Macintosh: PowerPC System Software)", value_of(0x70726F63u, &found) == 3 && found);

	memset(result_for, 0, sizeof result_for);
	result_for[0] = DUP_SELECTOR_ERR;
	installed = 0;
	CHECK("a selector the system answers itself is not an error", cfm_gestalt_install(record_install) == 0 && installed == 3);

	memset(result_for, 0, sizeof result_for);
	result_for[0] = PARAM_ERR;
	installed = 0;
	CHECK("another error is counted", cfm_gestalt_install(record_install) == 1 && installed == 3);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
