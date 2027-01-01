/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test of hl_bind.{h,c}: slot order, the real trivial provider reached through a fake engine, the stub hash
 * check and the provider open. trivial.c is linked in as a plain
 * object (the provider symbols are found with dlsym(RTLD_MAIN_ONLY)). "gone" as argument: trivial.c was built with
 * th_add renamed away, and the open must name it. Built by host_legs.sh with -DHL_TEST -DHL_BRIDGE_TEST. */
#include "../../../../src/startup/mldr/macos/hostlib/hl_bind.h"
#include "../../../../src/startup/mldr/macos/hostlib/hl_abi_hash.h"
#include "../../../../src/startup/mldr/macos/gmem.h"
#include <stdio.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_trivial;
extern const void *volatile th_last;
#define LIB (&emu_hl_lib_trivial)
#define IDX HL_LIB_TEST_TRIVIAL
static const struct hl_table TAB = { IDX, LIB, 0 };
static const struct hl_host_env ENV = { 0, 0x10000, 0x1000, 0, 0 };
/* the one-table open of these checks: the table of the trivial library with open step fn */
static int open1(const struct emu_hl_library *lib, int abi, int32_t (*fn)(const struct hl_host_env *), char *err)
{
	const struct hl_table t = { IDX, lib, fn };
	const struct hl_table *a[1] = { &t };
	return hl_provider_open(a, 1, abi, &ENV, err, 200);
}

_Static_assert(HL_NR_LAST == 0x4442ffffu && HL_LIB_BASE(HL_LIB_M68K_BRIDGE) == 0x44421000u && HL_LIB_BASE(HL_LIB_LIBDARLINGHOST) == HL_NR_BASE &&
	HL_LIB_COUNT * HL_LIB_SLOTS == 0x10000u, "the agreed layout of the trap numbers: 16 libraries of 4096");

static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static uint8_t datum[8];
static int unreadable, absent;
#define BASE 0x10000ull /* the image's host_base: the lookup gives a guest address, the host address is base + it */

/* A fake gmem_check: only the stub datum is readable, as 8 bytes for reading, unless the case says it is not. */
long gmem_check(uint64_t a, uint64_t len, unsigned acc)
{
	return !unreadable && a == (uint64_t)(uintptr_t)datum && len == 8 && acc == GMEM_PROT_READ ? 0 : GMEM_EFAULT;
}

uint64_t binder_lookup(const struct macho_image *img, const char *name)
{
	return !absent && !strcmp(name, "___dh_abi_hash") ? (uint64_t)(uintptr_t)datum - img->host_base : 0;
}

static void hash(void)
{
	struct macho_image img;
	memset(&img, 0, sizeof img);
	img.host_base = BASE;
	uint64_t h = hl_abi_hash(LIB, HL_LIB_BASE(IDX));
	for (int i = 0; i < 8; i++) datum[i] = (uint8_t)(h >> (56 - 8 * i));
	absent = unreadable = 0;
	CHECK(hl_stub_verify(&img, &TAB) == 1); /* most significant byte first */
	datum[7] ^= 1;
	CHECK(hl_stub_verify(&img, &TAB) == -1);
	datum[7] ^= 1;
	datum[0] ^= 0x80; /* the high half matters too */
	CHECK(hl_stub_verify(&img, &TAB) == -1);
	datum[0] ^= 0x80;
	unreadable = 1;
	CHECK(hl_stub_verify(&img, &TAB) == -1);
	unreadable = 0; absent = 1;
	CHECK(hl_stub_verify(&img, &TAB) == 0);
	absent = 0;

	/* the same functions at another base, or under another name, are another library: the hash differs and verify refuses */
	const struct hl_table other_base = { IDX - 1, LIB, 0 };
	CHECK(hl_abi_hash(LIB, HL_LIB_BASE(IDX - 1)) != h && hl_stub_verify(&img, &other_base) == -1);
	CHECK(hl_abi_hash(LIB, HL_LIB_BASE(IDX) + 1) != h && hl_abi_hash(LIB, HL_NR_BASE) != h);
	struct emu_hl_library renamed = *LIB;
	renamed.name = "trivial2";
	const struct hl_table other_name = { IDX, &renamed, 0 };
	CHECK(hl_abi_hash(&renamed, HL_LIB_BASE(IDX)) != h && hl_stub_verify(&img, &other_name) == -1);
	CHECK(hl_stub_verify(&img, NULL) == -1); /* a stub datum, and no table at all */
}

/* The fake engine: eight 64-bit arguments and a result. */
struct fr { uint64_t a[HL_MAX_ARGS]; int32_t res; int mark; };
static int fr32(const void *f, unsigned i, uint32_t *o) { *o = (uint32_t)((const struct fr *)f)->a[i]; return 0; }
static int frp(const void *f, unsigned i, uint64_t *o) { *o = ((const struct fr *)f)->a[i]; return 0; }
/* One engine per guest ABI, each marking the frame, so a result delivered through the wrong ABI's engine shows. */
#define ENG(n) static void frs##n(void *f, int32_t r) { ((struct fr *)f)->res = r; ((struct fr *)f)->mark = n + 1; }
ENG(0) ENG(1) ENG(2)
static const struct hl_engine_ops fake[3] = { { fr32, frp, frs0 }, { fr32, frp, frs1 }, { fr32, frp, frs2 } };

static uint8_t win[0x10000] __attribute__((aligned(16)));
static int nres;
static int32_t res0(const struct hl_host_env *e) { (void)e; nres++; return 0; }
static int32_t res9(const struct hl_host_env *e) { (void)e; nres++; return -9; }

static void reopen_host(void)
{
	hl_win_reset(); hl_engines_reset(); hl_bind_reset();
	for (int a = 0; a < EMU_HL_ABI_COUNT; a++) CHECK(!hl_register_engine(a, &fake[a]));
	CHECK(!hl_win_set(&(struct hl_win){ win, sizeof win, 0 }));
	hl_host_seal();
}

static void trap(const char *name, int abi)
{
	char err[200];
	reopen_host();
	CHECK(open1(LIB, abi, 0, err) == 0);
	const int slot = hl_find(LIB, name);
	struct fr f = { { 0 }, 0x5a5a, 0 };
	if (!strcmp(name, "th_add")) { f.a[0] = 40; f.a[1] = 2; f.a[2] = 0x100; }
	else f.a[0] = 0x200;
	th_last = 0;
	CHECK(slot >= 0 && hl_trap(HL_LIB_BASE(IDX) + (uint32_t)slot, &f) == f.res && f.res == 0);
	/* a copy on the stack, not the guest's address, whatever the guest arch */
	CHECK(th_last && ((const uint8_t *)th_last < win || (const uint8_t *)th_last >= win + sizeof win));
	if (!strcmp(name, "th_add")) CHECK(win[abi == EMU_HL_ABI_PPC32 ? 0x103 : 0x100] == 42);
	else CHECK(win[abi == EMU_HL_ABI_PPC32 ? 0x203 : 0x200] == 0xfe); /* th_fill: a = -2 */
}

/* The provider is looked up in the host executable only: libc's write must not be found. */
static void rtld(void)
{
	static const char strings[] = "\0write";
	static const struct emu_hl_type types[] = {
		{ EMU_HL_SINT, 0, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 0, 1, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
	};
	static const struct emu_hl_field fields[] = { { 0, 0, 0, 0, { 0, 0, 0 }, 0 } };
	static const uint16_t params[] = { 0 };
	static const struct emu_hl_ann anns[] = { { 0, 0, 0 } };
	static const struct emu_hl_func funcs[] = { { 1, 1, 0, 0 } };
	const struct emu_hl_library lib = { .name = "w", .soname = "w", .strings = strings, .types = types, .ntypes = 2,
		.fields = fields, .params = params, .anns = anns, .funcs = funcs, .nfuncs = 1 };
	char err[200] = "";
	reopen_host();
	CHECK(open1(&lib, EMU_HL_ABI_I386, 0, err) == -1 && strstr(err, "write"));
}


/* The list of tables: what a descriptor must be, and what no table owns. */
static void list(void)
{
	char err[200] = "";
	const struct hl_table a = { IDX, LIB, res0 }, twin = { IDX, LIB, res0 }, far = { HL_LIB_COUNT, LIB, res0 };
	const struct hl_table *two[2] = { &a, &twin }, *one_far[1] = { &far }, *one[1] = { &a };
	struct emu_hl_library big = *LIB;
	big.nfuncs = HL_LIB_SLOTS + 1;
	const struct hl_table huge = { IDX, &big, res0 };
	const struct hl_table *one_huge[1] = { &huge };
	reopen_host();
	nres = 0;
	CHECK(hl_provider_open(two, 2, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1 && strstr(err, "taken") && strstr(err, "trivial"));
	CHECK(hl_provider_open(one_far, 1, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1 && strstr(err, "past the last library"));
	CHECK(hl_provider_open(one_huge, 1, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1 && strstr(err, "do not fit") && nres == 0);
	/* a wrong second table: the first one's open step did not run either (no close step to undo it) */
	struct emu_hl_library big2 = *LIB;
	big2.nfuncs = HL_LIB_SLOTS + 1;
	const struct hl_table huge2 = { IDX + 1, &big2, res0 }, *good_huge[2] = { &a, &huge2 };
	CHECK(hl_provider_open(good_huge, 2, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1 && strstr(err, "do not fit") && nres == 0);
	CHECK(hl_provider_open(one, 0, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1 && strstr(err, "1 to 16"));
	CHECK(hl_provider_open(one, HL_LIB_COUNT + 1, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1);
	struct fr f = { { 0 }, 0x5a5a, 0 };
	CHECK(hl_trap(HL_LIB_BASE(IDX), &f) == HL_E_FAULT && f.res == 0x5a5a); /* all refused: nothing installed */
	CHECK(hl_provider_open(one, 1, EMU_HL_ABI_I386, &ENV, err, sizeof err) == 0);
	/* numbers no table owns: a library that is not opened, the first number past this one's functions, its last one */
	const uint32_t none[] = { HL_LIB_BASE(HL_LIB_LIBDARLINGHOST), HL_LIB_BASE(HL_LIB_M68K_BRIDGE) + 3, HL_LIB_BASE(IDX - 1) + HL_LIB_SLOTS - 1,
		HL_LIB_BASE(IDX) + (uint32_t)LIB->nfuncs, HL_LIB_BASE(IDX) + HL_LIB_SLOTS - 1, HL_LIB_BASE(IDX + 1) };
	for (size_t i = 0; i < sizeof none / sizeof none[0]; i++) {
		f = (struct fr){ { 0 }, 0x5a5a, 0 };
		th_last = 0;
		CHECK(hl_trap(none[i], &f) == HL_E_FAULT && f.res == HL_E_FAULT && f.mark == EMU_HL_ABI_I386 + 1 && !th_last);
	}
	CHECK(hl_trap(HL_NR_BASE - 1, &f) == HL_E_FAULT && hl_trap(HL_NR_LAST + 1, &f) == HL_E_FAULT);
}

int main(int argc, char **argv)
{
	char err[200] = "";
	if (argc > 1 && !strcmp(argv[1], "prod")) { /* hl_bind.c built without HL_BRIDGE_TEST: an open step is required */
		reopen_host();
		CHECK(open1(LIB, EMU_HL_ABI_I386, 0, err) == -1 && strstr(err, "no provider open step"));
		CHECK(open1(LIB, EMU_HL_ABI_I386, res0, err) == 0);
		printf("hl_bind_test prod: %d checks, %d failed\n", checks, bad);
		return bad != 0;
	}
	if (argc > 1 && !strcmp(argv[1], "gone")) { /* th_add is not in this executable, and libc's write is not a provider symbol */
		reopen_host();
		CHECK(open1(LIB, EMU_HL_ABI_I386, 0, err) == -1 && strstr(err, "th_add"));
		/* a good table (the library without th_add, its first function) followed by one whose symbol is missing: the first one's
		 * open step did not run, so no provider is left open */
		struct emu_hl_library rest = *LIB;
		rest.funcs++; rest.nfuncs--;
		const struct hl_table good = { IDX, &rest, res0 }, missing = { IDX + 1, LIB, res0 }, *both[2] = { &good, &missing };
		nres = 0;
		CHECK(hl_provider_open(both, 2, EMU_HL_ABI_I386, &ENV, err, sizeof err) == -1 && strstr(err, "th_add") && nres == 0);
		rtld();
		printf("hl_bind_test gone: %d checks, %d failed\n", checks, bad);
		return bad != 0;
	}
	hash();

	/* the table: names strictly increasing (so no duplicate), slot = hl_find, and it binds for every guest ABI */
	for (size_t i = 0; i < LIB->nfuncs; i++) {
		CHECK(hl_find(LIB, emu_hl_name(LIB, LIB->funcs[i].name)) == (int)i);
		CHECK(!i || strcmp(emu_hl_name(LIB, LIB->funcs[i - 1].name), emu_hl_name(LIB, LIB->funcs[i].name)) < 0);
	}
	for (int abi = 0; abi < 3; abi++) {
		reopen_host();
		CHECK(open1(LIB, abi, 0, err) == 0);
		CHECK(open1(LIB, abi, 0, err) == -1); /* once */
	}

	CHECK(hl_nr_in_range(0x44420000u) && hl_nr_in_range(0x4442ffffu) && hl_nr_in_range(0x44420000u + 3));
	CHECK(!hl_nr_in_range(0x4441ffffu) && !hl_nr_in_range(0x44430000u) && !hl_nr_in_range(0x144420000ull));
	CHECK(!hl_nr_in_range(0xffffffe0u) && !hl_nr_in_range(0xffffffff44420000ull));

	/* open step: -9 stops the open, names the library and installs nothing, 0 is called once */
	reopen_host();
	nres = 0;
	CHECK(open1(LIB, EMU_HL_ABI_I386, res9, err) == -1 && nres == 1 && strstr(err, "-9") && strstr(err, "trivial"));
	struct fr f = { { 0 }, 0x5a5a, 0 };
	CHECK(hl_trap(HL_LIB_BASE(IDX), &f) == HL_E_FAULT && f.res == 0x5a5a); /* no table: no call, no result */
	CHECK(open1(LIB, EMU_HL_ABI_I386, res0, err) == 0 && nres == 2);

	/* past the table: a fault through the engine, never a call */
	for (uint32_t nr = HL_LIB_BASE(IDX) + (uint32_t)LIB->nfuncs; nr <= HL_LIB_BASE(IDX) + (uint32_t)LIB->nfuncs + 1; nr++) {
		f.res = 0x5a5a; f.mark = 0;
		CHECK(hl_trap(nr, &f) == HL_E_FAULT && f.res == HL_E_FAULT && f.mark == EMU_HL_ABI_I386 + 1); /* the opened ABI's engine */
	}
	f.res = 0;
	CHECK(hl_trap(HL_NR_LAST, &f) == HL_E_FAULT && f.res == HL_E_FAULT);
	reopen_host();
	CHECK(open1(LIB, EMU_HL_ABI_PPC32, res0, err) == 0);
	f.mark = 0;
	CHECK(hl_trap(HL_NR_LAST, &f) == HL_E_FAULT && f.mark == EMU_HL_ABI_PPC32 + 1);

	list();

	/* the real trivial functions through the trap: a plain out value and a struct, on all three guest ABIs */
	for (int abi = 0; abi < 3; abi++) { trap("th_add", abi); trap("th_fill", abi); }

	printf("hl_bind_test: %d checks, %d failed\n", checks, bad);
	return bad != 0;
}
