/* SPDX-License-Identifier: GPL-3.0-only */
/* The Gestalt answers of a classic program (cfm_gestalt.c): the selectors and values that ssheven needs, and a refusal of the system. */
#include <string.h>

#include "cfm_gestalt.h"
#include "cfm_test.h"
#include "fixture.h"
#include "fixture_carbonlib.h"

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

/* Whether the container in buf imports CarbonLib: only the loader is parsed, nothing is prepared */
static int carbon(const uint8_t *buf, size_t len)
{
	struct pef_container c;
	struct pef_loader l;

	if (pef_open(buf, len, &c) != PEF_OK || pef_loader_open(&c, &l) != PEF_OK) {
		CHECK("the fixture parses", 0);
		return -1;
	}
	return cfm_gestalt_imports_carbon(&l);
}

static void test_imports_carbon(void)
{
	uint8_t b[FX_MAX];
	size_t len;

	len = fx_carbonlib(b);
	CHECK("the CarbonLib fixture imports CarbonLib", len != 0 && carbon(b, len) == 1);
	len = fx_hello(b, "StdCLib", "write", 0);
	CHECK("an application of StdCLib does not", len != 0 && carbon(b, len) == 0);
	len = fx_hello(b, "InterfaceLib", "w", 0);
	CHECK("nor one of InterfaceLib", len != 0 && carbon(b, len) == 0);
	len = fx_hello(b, "CarbonLib", "write", FX_LIB_WEAK);
	CHECK("a weak CarbonLib import counts", len != 0 && carbon(b, len) == 1);
	{
		static const uint32_t blr[1] = { 0x4E800020 };
		static const char *const names[2] = { "a", "b" };
		uint8_t *data, *table, t[24];

		/* CarbonLib then StdCLib, their two table entries swapped: CarbonLib is the second library, StdCLib the first */
		len = fx_import_app_from(b, sizeof b, "CarbonLib", blr, 1, 16, names, 2, &data);
		table = b + FX_CODE_AT + 8 + 16 + FX_LIB_TABLE;  /* the loader follows 8 bytes of code and 16 of data */
		memcpy(t, table, 24); memcpy(table, table + 24, 24); memcpy(table + 24, t, 24);
		CHECK("CarbonLib as the second library is found", len != 0 && carbon(b, len) == 1);
	}
	len = fx_hello(b, "CarbonLibX", "w", 0);
	CHECK("the name is matched exactly", len != 0 && carbon(b, len) == 0);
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
	CHECK("an installer that refuses with -5552 (NewGestaltValue style) is counted", cfm_gestalt_install(record_install) == 1 && installed == 3);

	memset(result_for, 0, sizeof result_for);
	result_for[0] = PARAM_ERR;
	installed = 0;
	CHECK("another error is counted", cfm_gestalt_install(record_install) == 1 && installed == 3);

	test_imports_carbon();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
