/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_prepare of a CFM-68K container (fixture_m68k.h, built byte by byte for these tests) on the posix host, which gives it real
   memory below 4 GiB: what a host that runs 68k code (cfm_host.runs_m68k) accepts and what it refuses, the entry points and
   relocated vectors, a library with no main, and the export lookup by name. Nothing here runs 68k code (check_m68k_call.c does).
   It pins GUESS X4 of src/frameworks/Carbon/LaunchCFMApp/GUESS.tsv. Exits 77 (ctest SKIP_RETURN_CODE) if the machine has no low
   addresses to map the guest at. */
#include "cfm_launch.h"
#include "cfm_run.h"
#include "cfm_host_posix.h"
#include "cfm_test.h"

#include "fixture_m68k.h"

static struct cfm_posix posix_state;
static struct cfm_host host;

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint32_t read32(uint32_t guest)
{
	return be32(cfm_posix_guest_to_host(&posix_state, guest));
}

static uint32_t unused_call(uint32_t tvect, uint32_t arg)
{
	(void)tvect; (void)arg;
	return 0;
}

static void test_arch_rules(void)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	uintptr_t before = posix_state.next;
	char msg[200];

	host.runs_m68k = 0;
	CHECK("a host that does not run 68k code refuses the fragment", len != 0
		&& cfm_prepare(file, len, &host, &frag, &err) == CFM_ERR_ARCH && posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("and says there is no 68K emulator", strstr(msg, "no 68K emulator") != NULL);

	/* the same container as a PowerPC one: the host that runs 68k code cannot run it (one architecture per host, C4) */
	host.runs_m68k = 1;
	memcpy(file + 8, "pwpc", 4);
	CHECK("a host that runs CFM-68K refuses a PowerPC fragment", cfm_prepare(file, len, &host, &frag, &err) == CFM_ERR_NOT_M68K
		&& posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("and says so", strstr(msg, "PowerPC") != NULL);

	len = fx68_build(file, sizeof file, FX68_APP | FX68_IMPORT);
	CHECK("a fragment that imports a symbol is refused before anything is mapped", len != 0
		&& cfm_prepare(file, len, &host, &frag, &err) == CFM_ERR_M68K_IMPORTS && posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("with its message", strstr(msg, "import symbols are not supported") != NULL);
	CHECK("naming the first import and its library", strstr(msg, "\"other_routine\" of \"OtherLib\"") != NULL);
	len = fx68_build(file, sizeof file, FX68_APP | FX68_IMPORT | FX68_EMPTY_FIRST);
	CHECK("a library before it that imports nothing is not the one named", len != 0
		&& cfm_prepare(file, len, &host, &frag, &err) == CFM_ERR_M68K_IMPORTS);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("the library whose range holds the first import is", strstr(msg, "\"other_routine\" of \"OtherLib\"") != NULL
		&& strstr(msg, "EmptyLib") == NULL);
}

static void test_application(void)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	uint32_t data, loader_at;
	uintptr_t before;

	host.runs_m68k = 1;
	CHECK("an application prepares", len != 0 && cfm_prepare(file, len, &host, &frag, &err) == CFM_OK);
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	CHECK("main and init are the first two vectors, and there is no term", frag.entries.main.present
		&& frag.entries.init.present && !frag.entries.term.present && frag.entries.init.address == data + FX68_V(FX68_INIT));
	CHECK("a vector holds the code address and the A5 world, both relocated, A5 not at the start of the section",
		read32(data + FX68_V(FX68_SUB3) + 4) == data + FX68_A5_OFF && read32(data + FX68_V(FX68_SUB3)) != 0
		&& read32(data + FX68_V(FX68_SUB3)) != read32(data + FX68_V(FX68_GETA5)));
	CHECK("the data word at A5 + 4 is as built", read32(data + FX68_MAGIC_AT) == FX68_MAGIC);
	cfm_fragment_free(&frag);

	/* main and init name 8-byte transition vectors: an offset with fewer than 8 bytes left in totalSize is refused */
	loader_at = be32(file + 40 + 2 * 28 + 20);
	before = posix_state.next;
	fx68_put32(file + loader_at + 4, FX68_DATA_LEN - 4);
	CHECK("a main vector that overruns totalSize by 4 bytes is refused before mapping",
		cfm_prepare(file, len, &host, &frag, &err) == CFM_ERR_PEF && err.pef == PEF_ERR_LOADER_SECTION
		&& posix_state.next == before);
	fx68_put32(file + loader_at + 4, FX68_V(FX68_MAIN));
	fx68_put32(file + loader_at + 12, FX68_DATA_LEN - 1);
	CHECK("an init vector at the last byte of totalSize is refused before mapping",
		cfm_prepare(file, len, &host, &frag, &err) == CFM_ERR_PEF && err.pef == PEF_ERR_LOADER_SECTION
		&& posix_state.next == before);
}

/* A library has no main: it prepares, cfm_run refuses it, and its exports are found by name as RT p. 8-22 hashes them */
static void test_library(void)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	uint32_t vec, vec2, main_result, i, sub3_val_at;

	host.runs_m68k = 1;
	CHECK("a CFM-68K library with no main prepares", len != 0 && cfm_prepare(file, len, &host, &frag, &err) == CFM_OK
		&& !frag.entries.main.present && !frag.entries.init.present);
	CHECK("cfm_run does not run it", cfm_run(&frag, &host, 0, &main_result, &err) == CFM_ERR_NO_MAIN);
	for (i = 0; i < FX68_COUNT; i++)
		if (!cfm_find_export(&frag, fx68_routines[i].name, &vec) || read32(vec + 4) == 0)
			break;
	CHECK("every export is found by its name, at a vector", i == FX68_COUNT);
	CHECK("the vectors are the fixture's, in order", cfm_find_export(&frag, "get_magic", &vec)
		&& cfm_find_export(&frag, "getsr", &vec2) && vec2 - vec == FX68_V(FX68_GETSR) - FX68_V(FX68_MAIN));
	CHECK("a data export is not a transition vector and is not found", !cfm_find_export(&frag, "magic_data", &vec));
	CHECK("a name that is not exported is not found", !cfm_find_export(&frag, "nothing", &vec) && !cfm_find_export(&frag, "sub", &vec)
		&& !cfm_find_export(&frag, "sub33", &vec) && !cfm_find_export(&frag, "", &vec));

	/* f->loader points into file: patching sub3's symbolValue exercises cfm_find_export's 8-byte section bounds check */
	sub3_val_at = be32(file + 40 + 2 * 28 + 20) + be32(file + 40 + 2 * 28 + 16) - 10u * (FX68_COUNT + 1u)
		+ 10u * (unsigned)FX68_SUB3 + 4u;
	CHECK("located sub3's export offset in the loader table", be32(file + sub3_val_at) == FX68_V(FX68_SUB3));
	fx68_put32(file + sub3_val_at, FX68_DATA_LEN - 8u);
	CHECK("an export at totalSize - 8 fits and is found", cfm_find_export(&frag, "sub3", &vec)
		&& vec == frag.section_address[1] + FX68_DATA_LEN - 8u);
	fx68_put32(file + sub3_val_at, FX68_DATA_LEN - 7u);
	CHECK("an export at totalSize - 7 overruns by 1 byte and is refused", !cfm_find_export(&frag, "sub3", &vec));
	fx68_put32(file + sub3_val_at, FX68_DATA_LEN);
	CHECK("an export at totalSize is refused", !cfm_find_export(&frag, "sub3", &vec));
	fx68_put32(file + sub3_val_at, 0xFFFFFFFFu);
	CHECK("an export offset that would wrap uint32_t is refused", !cfm_find_export(&frag, "sub3", &vec));

	cfm_fragment_free(&frag);
	CHECK("a fragment is released", frag.section_address == NULL && !cfm_find_export(&frag, "geta5", &vec));
}

/* cfm_prepare_placed: the data section (the A5 world of the classic image, C3) goes in a region the caller owns */
static const struct cfm_host *rec_real;
static uint8_t *rec_protected[8];
static unsigned rec_count, rec_maps;

static int rec_map(void *ctx, uint32_t length, uint8_t **at, uint32_t *address)
{
	rec_maps++;
	return rec_real->map(ctx, length, at, address);
}

static int rec_protect(void *ctx, uint8_t *at, uint32_t length, unsigned prot)
{
	if (rec_count < 8)
		rec_protected[rec_count++] = at;
	return rec_real->protect(ctx, at, length, prot);
}

static void test_placement(void)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	struct cfm_host recording = host;
	struct cfm_placement pl;
	uint8_t *region = NULL;
	uint32_t at = 0, data, maps_plain, i;
	uintptr_t before;
	char msg[200];

	host.runs_m68k = 1;
	CHECK("a page for the placement", host.map(host.ctx, CFM_PAGE_SIZE, &region, &at));
	rec_real = &host;
	recording.map = rec_map;
	recording.protect = rec_protect;
	CHECK("an unplaced application prepares", cfm_prepare(file, len, &recording, &frag, &err) == CFM_OK);
	maps_plain = rec_maps;
	cfm_fragment_free(&frag);

	pl.host = region; pl.address = at; pl.length = CFM_PAGE_SIZE;
	rec_maps = 0;
	CHECK("a placed application prepares", cfm_prepare_placed(file, len, &recording, &pl, &frag, &err) == CFM_OK);
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	CHECK("the data section's address is the placement's", data == at && frag.section_address[1] == at);
	CHECK("the vector words are the code address and the placement plus the A5 offset",
		read32(at + FX68_V(FX68_SUB3) + 4) == at + FX68_A5_OFF && read32(at + FX68_V(FX68_SUB3)) != 0);
	CHECK("the data is written into the placed region", read32(at + FX68_MAGIC_AT) == FX68_MAGIC);
	CHECK("no region was mapped for the data section: the code's alone", maps_plain == 2 && rec_maps == 1);
	for (i = 0; i < rec_count; i++)
		if (rec_protected[i] == region)
			break;
	CHECK("the placed region's protection is left alone", i == rec_count);
	cfm_fragment_free(&frag);

	before = posix_state.next;
	pl.length = FX68_DATA_LEN - 1;
	CHECK("a region one byte short is refused before anything is mapped", cfm_prepare_placed(file, len, &host, &pl, &frag, &err)
		== CFM_ERR_PLACEMENT && err.section == 1 && posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("and the message says the section needs more than the region holds",
		strstr(msg, "section 1 needs") != NULL && strstr(msg, "more than the region") != NULL);
	pl.length = FX68_DATA_LEN;
	CHECK("a region of exactly the section's size is enough", cfm_prepare_placed(file, len, &host, &pl, &frag, &err) == CFM_OK);
	cfm_fragment_free(&frag);

	file[40 + 24] = PEF_SECTION_UNPACKED_DATA;  /* section 0, the code, becomes a second data section */
	before = posix_state.next;
	pl.length = CFM_PAGE_SIZE;
	CHECK("a second data section is refused", cfm_prepare_placed(file, len, &host, &pl, &frag, &err) == CFM_ERR_PLACEMENT
		&& err.section == 1 && posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("and the message says it is a second data section", strstr(msg, "section 1 is a second") != NULL);
	file[40 + 24] = PEF_SECTION_CODE;
	file[40 + 28 + 24] = PEF_SECTION_CODE;  /* section 1, the data, becomes code: nothing is left to place */
	CHECK("a fragment with no data section is refused", cfm_prepare_placed(file, len, &host, &pl, &frag, &err) == CFM_ERR_PLACEMENT
		&& err.section == 3 && posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("and the message says there is no data section, naming no section",
		strstr(msg, "no unpacked or pattern data section") != NULL && strstr(msg, "section 3") == NULL);
	file[40 + 28 + 24] = PEF_SECTION_UNPACKED_DATA;
	pl.host = NULL;
	CHECK("a placement without a host pointer is refused", cfm_prepare_placed(file, len, &host, &pl, &frag, &err) == CFM_ERR_PLACEMENT
		&& posix_state.next == before);
	cfm_error_message(&err, msg, sizeof msg);
	CHECK("and the message says it has no host pointer, not a size misfit",
		strstr(msg, "no host pointer") != NULL && strstr(msg, "more than") == NULL);
}

int main(void)
{
	static const uintptr_t hints[] = { 0x10000000u, 0x30000000u, 0x50000000u, 0x70000000u };
	uint8_t *page;
	uint32_t address;
	unsigned h;

	for (h = 0; h < sizeof hints / sizeof hints[0]; h++) {
		cfm_posix_init(&posix_state, hints[h], unused_call, &host);
		if (host.map(host.ctx, 0x100000, &page, &address))  /* room for the fixture's sections */
			break;
	}
	if (h == sizeof hints / sizeof hints[0]) {
		if (!cfm_posix_init_window(&posix_state, 64ULL * 1024 * 1024, 0x00100000u, unused_call, &host)) {
			printf("SKIP: no low addresses or guest window to map the guest at\n");
			return 77;
		}
	} else {
		cfm_posix_init(&posix_state, hints[h] + 0x100000, unused_call, &host);
	}
	test_arch_rules();
	test_application();
	test_library();
	test_placement();
	cfm_posix_destroy_window(&posix_state);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
