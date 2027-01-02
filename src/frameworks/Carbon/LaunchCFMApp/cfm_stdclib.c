/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_stdclib.h"

#include <string.h>

/* cfm_setjmp.s, assembled: __setjmp at word 0, longjmp at word LONGJMP_WORD, the address of the slot table
   in the last word */
const uint32_t cfm_stdclib_code[] = {
	0x7C0802A6, 0x429F0005, 0x7D6802A6, 0x7C0803A6,
	0x816B0174, 0x392BFF10, 0x39800040, 0x7D8903A6,
	0x392900F0, 0x81890000, 0x7C0C1800, 0x41820038,
	0x4200FFF0, 0x392BFF10, 0x39800040, 0x7D8903A6,
	0x392900F0, 0x7D804828, 0x2C0C0000, 0x40820010,
	0x7C60492D, 0x40C2FFF0, 0x4800000C, 0x4200FFE4,
	0x7FE00008, 0x81810014, 0x90290004, 0x91890008,
	0x9009000C, 0x7D800026, 0x91890010, 0xBDA90014,
	0xD9C90060, 0xD9E90068, 0xDA090070, 0xDA290078,
	0xDA490080, 0xDA690088, 0xDA890090, 0xDAA90098,
	0xDAC900A0, 0xDAE900A8, 0xDB0900B0, 0xDB2900B8,
	0xDB4900C0, 0xDB6900C8, 0xDB8900D0, 0xDBA900D8,
	0xDBC900E0, 0xDBE900E8, 0x91230000, 0x80490008,
	0x38600000, 0x4E800020, 0x429F0005, 0x7D6802A6,
	0x816B00A0, 0x81230000, 0x7D8B4850, 0x280C3C00,
	0x40800088, 0x81890000, 0x7C0C1800, 0x4082007C,
	0xB9A90014, 0xC9C90060, 0xC9E90068, 0xCA090070,
	0xCA290078, 0xCA490080, 0xCA690088, 0xCA890090,
	0xCAA90098, 0xCAC900A0, 0xCAE900A8, 0xCB0900B0,
	0xCB2900B8, 0xCB4900C0, 0xCB6900C8, 0xCB8900D0,
	0xCBA900D8, 0xCBC900E0, 0xCBE900E8, 0x81890010,
	0x7D8FF120, 0x8009000C, 0x7C0803A6, 0x80290004,
	0x80490008, 0x7C832378, 0x2C030000, 0x40820008,
	0x38600001, 0x4E800020, 0x7FE00008, 0x00000000,
};
const unsigned cfm_stdclib_code_words = sizeof cfm_stdclib_code / sizeof cfm_stdclib_code[0];

enum {
	LONGJMP_WORD = 54, TABLE_WORD = 95,
	CODE_BYTES = CFM_PAGE_SIZE,
	/* the data region: __C_phase, __target_for_exit, then the slots, in pages of their own */
	TARGET_AT = CFM_STDCLIB_C_PHASE_SIZE,
	TABLE_AT = CFM_PAGE_SIZE,
	/* after the slots, a page of the other data names: _IntEnv, _exit_status and __NubAt3 (GUESS S8) */
	EXTRA_AT = TABLE_AT + ((CFM_STDCLIB_SLOTS * CFM_STDCLIB_SLOT + CFM_PAGE_SIZE - 1) / CFM_PAGE_SIZE) * CFM_PAGE_SIZE,
	EXIT_STATUS_AT = EXTRA_AT + 16, MAC_OS_ERR_AT = EXTRA_AT + 32, NUB_AT3_AT = EXTRA_AT + 64,
	/* __p_CType, a word that points at the second byte of the classification table: the table has an entry for EOF (-1) before
	   the 256 of the unsigned char values (GUESS S9) */
	CTYPE_PTR_AT = NUB_AT3_AT + CFM_STDCLIB_NUB_AT3_SIZE, CTYPE_TABLE_AT = CTYPE_PTR_AT + 4,
	DATA_BYTES = EXTRA_AT + CFM_PAGE_SIZE,
};
_Static_assert(CTYPE_TABLE_AT + 1 + 256 <= DATA_BYTES, "__NubAt3 and the classification table fit the page");
_Static_assert(sizeof cfm_stdclib_code <= CODE_BYTES, "the code is one page");
_Static_assert(TARGET_AT + CFM_STDCLIB_TARGET_SIZE <= TABLE_AT, "the two objects fit the first page");
_Static_assert(sizeof cfm_stdclib_code / sizeof cfm_stdclib_code[0] == TABLE_WORD + 1, "the table address is the last word");

static const struct { const char *name; enum cfm_stdclib_kind kind; } names[] = {
	{ "__setjmp", CFM_STDCLIB_CODE }, { "longjmp", CFM_STDCLIB_CODE },
	{ "__C_phase", CFM_STDCLIB_DATA }, { "__target_for_exit", CFM_STDCLIB_DATA },
	{ "_IntEnv", CFM_STDCLIB_DATA }, { "_exit_status", CFM_STDCLIB_DATA }, { "MacOSErr", CFM_STDCLIB_DATA }, { "__NubAt3", CFM_STDCLIB_DATA },
	{ "__p_CType", CFM_STDCLIB_DATA },
};

enum cfm_stdclib_kind cfm_stdclib_kind(const char *name)
{
	size_t i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		if (strcmp(name, names[i].name) == 0)
			return names[i].kind;
	return CFM_STDCLIB_NONE;
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* The classification of c in the C locale (ISO C 7.4.1, ASCII), in the bits of cfm_stdclib.h. 0 for EOF and for 128 to 255. */
uint8_t cfm_stdclib_ctype(int c)
{
	uint8_t bits = 0;

	if (c < 0 || c > 127)
		return 0;
	if (c >= 'A' && c <= 'Z')
		bits |= CFM_CTYPE_UPPER;
	if (c >= 'a' && c <= 'z')
		bits |= CFM_CTYPE_LOWER;
	if (c >= '0' && c <= '9')
		bits |= CFM_CTYPE_DIGIT | CFM_CTYPE_XDIGIT;
	if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))
		bits |= CFM_CTYPE_XDIGIT;
	if (c == ' ' || (c >= '\t' && c <= '\r'))
		bits |= CFM_CTYPE_SPACE;
	if (c > ' ' && c < 127 && !(bits & (CFM_CTYPE_UPPER | CFM_CTYPE_LOWER | CFM_CTYPE_DIGIT)))
		bits |= CFM_CTYPE_PUNCT;
	if (c < ' ' || c == 127)
		bits |= CFM_CTYPE_CNTRL;
	if (c == ' ')
		bits |= CFM_CTYPE_BLANK;
	return bits;
}

int cfm_stdclib_install(const struct cfm_host *host, struct cfm_stdclib *s)
{
	uint8_t *code, *data;
	uint32_t code_at, data_at;
	unsigned i;

	if (host->flush == NULL)  /* code written at run time needs it (cfm_host.h) */
		return 0;
	if (!host->map(host->ctx, CODE_BYTES, &code, &code_at) || !host->map(host->ctx, DATA_BYTES, &data, &data_at))
		return 0;
	for (i = 0; i < cfm_stdclib_code_words; i++)
		put32(code + 4 * i, i == TABLE_WORD ? data_at + TABLE_AT : cfm_stdclib_code[i]);
	host->flush(host->ctx, code_at, 4 * cfm_stdclib_code_words);
	if (!host->protect(host->ctx, code, CODE_BYTES, CFM_PROT_READ | CFM_PROT_EXEC))
		return 0;
	s->setjmp_code = code_at;
	s->longjmp_code = code_at + 4 * LONGJMP_WORD;
	s->c_phase = data_at;
	s->target_for_exit = data_at + TARGET_AT;
	s->int_env = data_at + EXTRA_AT;
	s->exit_status = data_at + EXIT_STATUS_AT;
	s->mac_os_err = data_at + MAC_OS_ERR_AT;
	s->nub_at3 = data_at + NUB_AT3_AT;
	for (i = 0; i < 257; i++)
		data[CTYPE_TABLE_AT + i] = cfm_stdclib_ctype((int)i - 1);
	put32(data + CTYPE_PTR_AT, data_at + CTYPE_TABLE_AT + 1);
	s->ctype = data_at + CTYPE_PTR_AT;
	s->installed = 1;
	return 1;
}

uint32_t cfm_stdclib_address(const struct cfm_stdclib *s, const char *name)
{
	if (strcmp(name, "__setjmp") == 0)
		return s->setjmp_code;
	if (strcmp(name, "longjmp") == 0)
		return s->longjmp_code;
	if (strcmp(name, "__C_phase") == 0)
		return s->c_phase;
	if (strcmp(name, "__target_for_exit") == 0)
		return s->target_for_exit;
	if (strcmp(name, "_IntEnv") == 0)
		return s->int_env;
	if (strcmp(name, "_exit_status") == 0)
		return s->exit_status;
	if (strcmp(name, "MacOSErr") == 0)
		return s->mac_os_err;
	if (strcmp(name, "__p_CType") == 0)
		return s->ctype;
	return strcmp(name, "__NubAt3") == 0 ? s->nub_at3 : 0;
}
