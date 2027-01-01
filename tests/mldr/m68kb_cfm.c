// Copyright (C) 2026 Darling contributors
//
// LaunchCFMApp's 68k host (cfm_m68k.c) over the guest wrapper (cfm_m68k_stub.c) and the provider shim, in one process, in a window:
// cfm_m68k_call of a routine through the wrapper's slices (DARLING_M68K_SLICE) gives the same D0 for every slice and never sees a
// POLL (its budget is 0); the region the host maps for the engine must be aligned to CFM_M68K_REGION_ALIGN or the open is
// refused, and the register block's page is rounded up to it, so that the shim can pin it whole.
#include "cfm_m68k.h"
#include "m68kb_test.h"

int64_t stub_test_time(void) { return 1000; }
uint32_t stub_test_zone(void) { return 3600; }
const uint8_t* stub_test_guest(uint32_t address) { return G(address); }

#define REGION_AT 0x10000000u
static uint32_t next_at = REGION_AT;
static unsigned unmapped;
static uint32_t skew; // what a mapper gives wrongly: an address that the host's pages would cut

static int host_map(void* ctx, uint32_t length, uint8_t** host, uint32_t* address)
{
	(void) ctx;
	if (length % CFM_M68K_REGION_ALIGN != 0)
	{
		printf("FAIL: the host is asked for a length of %u, not a multiple of the host's page\n", length);
		atomic_fetch_add(&failures, 1);
		return 0;
	}
	if (map(next_at, length) != G(next_at))
		return 0;
	*host = G(next_at);
	*address = next_at + skew;
	next_at += length;
	return 1;
}
static int host_protect(void* ctx, uint8_t* host, uint32_t length, unsigned prot)
{
	(void) ctx;
	return mprotect(host, length, (prot & CFM_PROT_READ ? PROT_READ : 0) | (prot & CFM_PROT_WRITE ? PROT_WRITE : 0)) == 0;
}
static void host_unmap(void* ctx, uint8_t* host, uint32_t length)
{
	(void) ctx;
	mprotect(host, length, PROT_READ | PROT_WRITE);
	unmapped++;
}
static const struct cfm_host host = { .map = host_map, .protect = host_protect, .unmap = host_unmap };

// D0 = 0; D1 = 199; do { D0++ } while (D1-- != 0); RTS: D0 is 200, about 400 instructions; the transition vector is {code, A5}
static void call_loop(struct cfm_m68k* m, uint32_t* d0, enum cfm_m68k_status* st)
{
	const uint32_t tvect = 0x00C50000u, code = 0x00C51000u;
	struct cfm_m68k_error err;
	PUT(code, 0x7000, 0x323C, 199, 0x5280, 0x51C9, 0xFFFC, 0x4E75);
	wr32(tvect, code);
	wr32(tvect + 4, 0);
	*d0 = 0;
	*st = cfm_m68k_call(m, tvect, NULL, 0, 0, d0, &err);
}

static void region_checks(void)
{
	static const char* const slices[] = { "1", "3", "1000", "20000" };
	for (unsigned i = 0; i < sizeof(slices) / sizeof(slices[0]); i++)
	{
		char what[100];
		struct cfm_m68k m;
		struct cfm_m68k_error err;
		uint32_t d0;
		enum cfm_m68k_status st;
		setenv("DARLING_M68K_SLICE", slices[i], 1);
		CHECK_CODE(cfm_m68k_open(&m, &host, M68K_MODEL_68030, 0x10000, &err), CFM_M68K_OK, "open over the wrapper");
		if (m.ctx == NULL)
			continue;
		check(m.region_address % CFM_M68K_REGION_ALIGN == 0, "the region is aligned");
		check(m.region_length % CFM_M68K_REGION_ALIGN == 0, "and so is its length: the register block's page is rounded up");
		call_loop(&m, &d0, &st);
		snprintf(what, sizeof what, "slice %s: cfm_m68k_call returns (no POLL reaches a budget of 0)", slices[i]);
		check(st == CFM_M68K_OK, what);
		snprintf(what, sizeof what, "slice %s: D0 is 200", slices[i]);
		check(d0 == 200, what);
		cfm_m68k_close(&m);
	}
	// a region that the host's pages would cut: refused before the engine is made, and unmapped again; the error says which address
	struct cfm_m68k m;
	struct cfm_m68k_error err;
	const unsigned before = unmapped, pins = (unsigned) atomic_load(&pin_calls);
	skew = 0x1000u;
	const uint32_t bad = next_at + skew;
	memset(&err, 0, sizeof err);
	check(cfm_m68k_open(&m, &host, M68K_MODEL_68030, 0x10000, &err) == CFM_M68K_ERR_MEMORY, "a region at a 4 KiB address is refused");
	check(err.value == bad, "and the error has that address, not 0 (the close clears the struct)");
	skew = 0;
	check(unmapped == before + 1, "and given back");
	check((unsigned) atomic_load(&pin_calls) == pins, "and no engine was made on it");
	// the caller's own low memory and stubs are pinned by host pages too
	struct cfm_m68k_config cfg = { .model = M68K_MODEL_68030, .stack_size = 0x10000, .lowmem = REGION_AT + 0x1000u };
	memset(&err, 0, sizeof err);
	check(cfm_m68k_open_config(&m, &host, &cfg, &err) == CFM_M68K_ERR_MEMORY && err.value == cfg.lowmem, "a low memory at a 4 KiB address is refused");
	cfg.lowmem = 0;
	cfg.stubs = REGION_AT + 0x2000u;
	cfg.nstubs = 512;
	memset(&err, 0, sizeof err);
	check(cfm_m68k_open_config(&m, &host, &cfg, &err) == CFM_M68K_ERR_MEMORY && err.value == cfg.stubs, "and stubs at an 8 KiB address");
	check(unmapped == before + 3, "both given back");
}

int main(void)
{
	watchdog(170);
	if (!map_window())
		return 1;
	open_shim();
	region_checks();
	check(pins_balanced(), "every unpin matches a pin, and nothing is left pinned");
	if (atomic_load(&failures))
	{
		printf("%d check(s) failed\n", atomic_load(&failures));
		return 1;
	}
	printf("PASS m68kb_cfm\n");
	return 0;
}
