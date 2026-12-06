/* SPDX-License-Identifier: GPL-3.0-only */
/* The section layout of LaunchCFMApp (cfm_layout.c): page rounding in 64 bits, the alignment limit (GUESS L7)
   and the protection by kind (GUESS L10). */
#include "cfm_layout.h"
#include "cfm_test.h"

static struct pef_section sec(uint8_t kind, uint32_t total, uint8_t alignment)
{
	struct pef_section s;

	memset(&s, 0, sizeof s);
	s.kind = kind; s.total_size = total; s.alignment = alignment;
	return s;
}

static void test_region_length(void)
{
	uint32_t len = 77;
	uint64_t detail = 0;
	struct pef_section s;
	unsigned a;

	s = sec(PEF_SECTION_UNPACKED_DATA, 0, 2);
	CHECK("an empty section has no region", cfm_region_length(&s, &len, &detail) == CFM_OK && len == 0);
	s = sec(PEF_SECTION_UNPACKED_DATA, 1, 2);
	CHECK("1 byte is a page", cfm_region_length(&s, &len, &detail) == CFM_OK && len == 4096);
	s.total_size = 4096;
	CHECK("a page is a page", cfm_region_length(&s, &len, &detail) == CFM_OK && len == 4096);
	s.total_size = 4097;
	CHECK("a page and a byte are two pages", cfm_region_length(&s, &len, &detail) == CFM_OK && len == 8192);
	s.total_size = 0xFFFFF000u;
	CHECK("the last whole page below 4 GiB fits", cfm_region_length(&s, &len, &detail) == CFM_OK
		&& len == 0xFFFFF000u);
	s.total_size = 0xFFFFF001u;
	CHECK("a byte more rounds up to 2^32 and is too big", cfm_region_length(&s, &len, &detail) == CFM_ERR_TOO_BIG
		&& detail == 0x100000000ull && len == 0);
	s.total_size = 0xFFFFFFFFu;
	CHECK("0xFFFFFFFF is too big, not truncated to 0", cfm_region_length(&s, &len, &detail) == CFM_ERR_TOO_BIG
		&& detail == 0x100000000ull);
	for (a = 0; a <= 12; a++) {
		s = sec(PEF_SECTION_UNPACKED_DATA, 5, (uint8_t)a);
		if (cfm_region_length(&s, &len, &detail) != CFM_OK || len != 4096)
			break;
	}
	CHECK("every alignment up to 2^12 is free", a == 13);
	s = sec(PEF_SECTION_UNPACKED_DATA, 5, 13);
	len = 77;
	CHECK("2^13 is refused, and says so", cfm_region_length(&s, &len, &detail) == CFM_ERR_ALIGNMENT && detail == 13
		&& len == 0);
	s = sec(PEF_SECTION_UNPACKED_DATA, 5, 255);
	CHECK("2^255 is refused", cfm_region_length(&s, &len, &detail) == CFM_ERR_ALIGNMENT && detail == 255);
	s = sec(PEF_SECTION_UNPACKED_DATA, 0xFFFFFFFFu, 13);
	CHECK("alignment is judged before size", cfm_region_length(&s, &len, &detail) == CFM_ERR_ALIGNMENT);
	s = sec(PEF_SECTION_UNPACKED_DATA, 0, 13);
	CHECK("an empty section is not mapped, so its alignment is moot", cfm_region_length(&s, &len, &detail) == CFM_OK
		&& len == 0);
}

static void test_prot(void)
{
	CHECK("the protection bits are distinct", (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC) == 7);
	CHECK("code is read and execute", cfm_section_prot(PEF_SECTION_CODE) == (CFM_PROT_READ | CFM_PROT_EXEC));
	CHECK("unpacked data stays as mapped", cfm_section_prot(PEF_SECTION_UNPACKED_DATA) == 0);
	CHECK("pattern data stays as mapped", cfm_section_prot(PEF_SECTION_PATTERN_DATA) == 0);
	CHECK("constant is read only", cfm_section_prot(PEF_SECTION_CONSTANT) == CFM_PROT_READ);
	CHECK("executable data is read, write and execute", cfm_section_prot(PEF_SECTION_EXECUTABLE_DATA)
		== (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC));
	CHECK("loader, debug, exception and traceback are not touched", cfm_section_prot(PEF_SECTION_LOADER) == 0
		&& cfm_section_prot(PEF_SECTION_DEBUG) == 0 && cfm_section_prot(PEF_SECTION_EXCEPTION) == 0
		&& cfm_section_prot(PEF_SECTION_TRACEBACK) == 0);
	CHECK("an unknown kind is not touched", cfm_section_prot(9) == 0 && cfm_section_prot(255) == 0);
}

static void test_messages(void)
{
	char buf[200];
	struct cfm_error e;

	memset(&e, 0, sizeof e);
	e.status = CFM_ERR_ALIGNMENT; e.section = 2; e.value = 13;
	CHECK("alignment message", cfm_error_message(&e, buf, sizeof buf) > 0
		&& strcmp(buf, "section 2 asks for 2^13 alignment, more than a page") == 0);
	e.status = CFM_ERR_TOO_BIG; e.section = 1; e.value = 0x100000000ull;
	CHECK("cannot-fit message", strcmp((cfm_error_message(&e, buf, sizeof buf), buf),
		"section 1 needs 4294967296 bytes of pages, which cannot fit the 32-bit guest") == 0);
	CHECK("a short buffer is cut, not overrun", (cfm_error_message(&e, buf, 5), strlen(buf) == 4));
	CHECK("every status has a name", strcmp(cfm_status_string(CFM_OK), "ok") == 0
		&& strcmp(cfm_status_string(CFM_ERR_ALIGNMENT), "alignment") == 0
		&& strcmp(cfm_status_string(CFM_ERR_TOO_BIG), "too-big") == 0
		&& strcmp(cfm_status_string((enum cfm_status)99), "unknown") == 0);
}

int main(void)
{
	test_region_length();
	test_prot();
	test_messages();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
