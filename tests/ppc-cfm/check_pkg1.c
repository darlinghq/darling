/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 1 (Script Manager, Text Utilities (and their old names), Text Services Manager, Dictionary Manager): the
   bridge rows with a fake of Darling's Carbon and a guest memory, and the old names' aliases through cfm_resolve.c. */
#include "cfm_bridge.h"
#include "cfm_pkg1.h"
#include "cfm_resolve.h"
#include "cfm_test.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg1_rows.inc"
	{ NULL, NULL, NULL },
};

static const char *const aliases[][2] = {
#include "cfm_pkg1_aliases.inc"
};

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 256, CODE = 0x7000u };

struct fake {
	uint8_t mem[GUEST_SIZE];
	const char *asked;                  /* the Carbon routine asked for last */
	uint32_t args[CFM_INVOKE_ARGS];     /* what it was called with */
	uint32_t returns;
	const char *wanted;                 /* the one symbol the fake images have */
};

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;

	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return f->mem + (address - GUEST_BASE);
}

static int fake_carbon(void *ctx, const char *name, uint32_t *address)
{
	struct fake *f = ctx;

	f->asked = name;
	*address = CODE;
	return 1;
}

static uint32_t fake_call(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	struct fake *f = ctx;

	(void)code;
	memcpy(f->args, args, sizeof f->args);
	return f->returns;
}

static struct fake fake;
static struct cfm_toolbox_source source;
static struct cfm_bridge_env env;

/* calls the row of name with the arguments, returning r3 */
static uint32_t call(const char *name, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2, a3, a4 }, result = 0x5A5A5A5Au;

	CHECK(name, r != NULL && r->fn(&env, args, &result) == NULL);
	return result;
}

/* the Script Manager and Text Utilities rows: which Carbon routine each asks for, with what, and what comes back */
static void check_text(void)
{
	fake.returns = 0x0000FFFFu;
	CHECK("CharByte", call("CharByte", 0x100, 3, 0, 0, 0) == 0xFFFFFFFFu && strcmp(fake.asked, "CharacterByteType") == 0
		&& fake.args[0] == 0x100 && fake.args[1] == 3 && fake.args[2] == 0);
	CHECK("CharType", call("CharType", 0x100, 3, 0, 0, 0) == 0xFFFFFFFFu && strcmp(fake.asked, "CharacterType") == 0);
	fake.returns = 1;
	CHECK("ParseTable", call("ParseTable", 0x100, 0, 0, 0, 0) == 1 && strcmp(fake.asked, "FillParseTable") == 0);
	call("LowerText", 0x100, 4, 0, 0, 0);
	CHECK("LowerText", strcmp(fake.asked, "LowercaseText") == 0 && fake.args[1] == 4 && fake.args[2] == 0);
	call("UpperText", 0x100, 4, 0, 0, 0);
	CHECK("UpperText", strcmp(fake.asked, "UppercaseText") == 0);
	call("StripText", 0x100, 4, 0, 0, 0);
	CHECK("StripText", strcmp(fake.asked, "StripDiacritics") == 0);
	call("StripUpperText", 0x100, 4, 0, 0, 0);
	CHECK("StripUpperText", strcmp(fake.asked, "UppercaseStripDiacritics") == 0);
	fake.returns = 0xFFFFu;
	CHECK("IUMagString", call("IUMagString", 1, 2, 3, 4, 9) == 0xFFFFFFFFu && strcmp(fake.asked, "CompareText") == 0
		&& fake.args[3] == 4 && fake.args[4] == 0);
	fake.returns = 0x12345;
	CHECK("PortionText", call("PortionText", 0x100, 7, 0, 0, 0) == 0x12345 && strcmp(fake.asked, "PortionLine") == 0
		&& fake.args[2] == 0 && fake.args[3] == 0x00010001u && fake.args[4] == 0x00010001u);
	{
		const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", "NFindWord");
		uint32_t args[CFM_BRIDGE_ARGS] = { 1, 2, 3, 1, 0xFFFFFFFFu, 6 }, result;

		CHECK("NFindWord", r != NULL && r->fn(&env, args, &result) == NULL && strcmp(fake.asked, "FindWordBreaks") == 0
			&& fake.args[4] == 0xFFFFFFFFu && fake.args[5] == 6 && fake.args[6] == 0);
	}
	call("GetFormatOrder", GUEST_BASE, 2, 4, 0, 0);
	CHECK("GetFormatOrder", memcmp(fake.mem, "\0\2\0\3\0\4", 6) == 0);
	call("GetFormatOrder", GUEST_BASE, 2, 4, 1, 0);
	CHECK("GetFormatOrder right to left", memcmp(fake.mem, "\0\4\0\3\0\2", 6) == 0);
	CHECK("no patch address", call("GetScriptUtilityAddress", 0, 0, 0, 0, 0) == 0 && call("GetScriptQDPatchAddress", 0, 0, 0, 0, 0) == 0);
	CHECK("font flags leave r3 alone", call("SetFontLock", 1, 0, 0, 0, 0) == 0x5A5A5A5Au);
}

static void check_tsm(void)
{
	CHECK("component call", call("ActivateTextService", 0x1234, 0, 0, 0, 0) == 0x80008001u);
	CHECK("TextServiceEvent", call("TextServiceEvent", 0x1234, 0, 0, 0, 0) == 0x80008001u);
	memset(fake.mem, 0xAA, 8);
	CHECK("front service window", call("GetFrontServiceWindow", GUEST_BASE, 0, 0, 0, 0) == 0
		&& memcmp(fake.mem, "\0\0\0\0\xAA", 5) == 0);
	memset(fake.mem, 0xAA, 8);
	CHECK("find service window", call("FindServiceWindow", 0, GUEST_BASE, 0, 0, 0) == 0 && memcmp(fake.mem, "\0\0\0\0", 4) == 0);
	CHECK("close service window", call("CloseServiceWindow", 0, 0, 0, 0, 0) == (uint32_t)-50);
	CHECK("new service window", call("NewServiceWindow", 0, 0, 0, 0, 0) == (uint32_t)-50);
	CHECK("send AE", call("SendAEFromTSMComponent", 0, 0, 0, 0, 0) == (uint32_t)-2508);
}

static void check_dictionary(void)
{
	static const char *const by_reference[] = { "CloseDictionary", "InsertRecordToDictionary", "DeleteRecordFromDictionary",
		"FindRecordInDictionary", "GetDictionaryInformation", "CompactDictionary" };
	unsigned i;

	memset(fake.mem, 0xAA, 8);
	CHECK("OpenDictionary", call("OpenDictionary", 1, 3, GUEST_BASE, 0, 0) == (uint32_t)-410 && memcmp(fake.mem, "\0\0\0\0\xAA", 5) == 0);
	CHECK("InitializeDictionary", call("InitializeDictionary", 1, 129, 0, 0, 0) == (uint32_t)-4);
	for (i = 0; i < sizeof by_reference / sizeof by_reference[0]; i++)
		CHECK(by_reference[i], call(by_reference[i], 7, 0, 0, 0, 0) == (uint32_t)-410);
	memset(fake.mem, 0xAA, 8);
	CHECK("FindRecordByIndexInDictionary", call("FindRecordByIndexInDictionary", 7, 0, 0, GUEST_BASE, 0) == (uint32_t)-410
		&& fake.mem[0] == 0 && fake.mem[1] == 0xAA);
}

static int fake_open(void *ctx, const char *path)
{
	(void)ctx; (void)path;
	return 1;
}

static int fake_has_library(void *ctx, const char *name)
{
	(void)ctx; (void)name;
	return 1;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	struct fake *f = ctx;

	(void)path;
	*address = CODE;
	return strcmp(name, f->wanted) == 0;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;

	*host = f->mem;
	*address = GUEST_BASE;
	return 1;
}

/* an import of each old name from InterfaceLib resolves when the images have only the new one */
static void check_aliases(void)
{
	struct cfm_host host;
	struct cfm_resolve resolve;
	struct pef_resolver resolver;
	struct pef_import_library lib;
	struct pef_import_symbol sym;
	uint32_t address;
	unsigned i;

	memset(&host, 0, sizeof host);
	memset(&resolve, 0, sizeof resolve);
	memset(&lib, 0, sizeof lib);
	host.ctx = &fake;
	host.open_library = fake_open;
	host.has_library = fake_has_library;
	host.lookup = fake_lookup;
	host.alloc_tvect = fake_tvect;
	resolve.host = &host;
	cfm_resolver(&resolve, &resolver);
	lib.name = "InterfaceLib";
	lib.symbol_count = 1;
	for (i = 0; i < sizeof aliases / sizeof aliases[0]; i++) {
		sym.name = aliases[i][0];
		sym.symbol_class = PEF_SYMBOL_TVECT;
		sym.weak = 0;
		fake.wanted = aliases[i][1];
		CHECK(aliases[i][0], resolver.find_symbol(resolver.ctx, &lib, &sym, &address));
	}
}

int main(void)
{
	unsigned i;

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	source.ctx = &fake;
	source.carbon = fake_carbon;
	env.ctx = &fake;
	env.guest = fake_guest;
	env.call = fake_call;
	env.tb = &source;
	check_text();
	check_tsm();
	check_dictionary();
	check_aliases();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
