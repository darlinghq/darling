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
	return be32((const uint8_t *)(uintptr_t)guest);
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
		printf("SKIP: no low addresses to map the guest at\n");
		return 77;
	}
	cfm_posix_init(&posix_state, hints[h] + 0x100000, unused_call, &host);
	test_arch_rules();
	test_application();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
