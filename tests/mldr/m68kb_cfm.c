// Copyright (C) 2026 Darling contributors
//
// LaunchCFMApp's 68k host (cfm_m68k.c) over the guest wrapper (cfm_m68k_stub.c) and the provider shim, in one process, in a window:
// cfm_m68k_call of a routine through the wrapper's slices (DARLING_M68K_SLICE) gives the same D0 for every slice and never sees a
// POLL (its budget is 0). The host that gives 4 KiB pieces at any multiple of 4 KiB (a guest's mmap): the region is moved inside a map
// that is longer by the difference, so that it is aligned to CFM_M68K_REGION_ALIGN and the shim can pin its pieces whole.
#include "cfm_m68k.h"
#include "m68kb_test.h"

int64_t stub_test_time(void) { return 1000; }
uint32_t stub_test_zone(void) { return 3600; }
const uint8_t* stub_test_guest(uint32_t address) { return G(address); }

#define REGION_AT 0x10000000u
#define HOST_PAGE 0x4000u // the host's page, what CFM_M68K_REGION_ALIGN is built as
static uint32_t next_at = REGION_AT;
// What a guest whose mmap gives 4 KiB pieces does: the address is at `offset` bytes into the host's page, not at its start. The test
// host has 16 KiB pages, so it maps a whole aligned extent (and more) and hands out an address inside it; it records what it gave.
static uint32_t offset;
static uint8_t* forced; // the memory given for force_at
static size_t forced_size;
static uint32_t force_at; // if not 0, the map is given at this guest address, on memory of its own, for maps that the open must refuse
static uint64_t force_end; // if not 0, the map is given so that it ends exactly there (it may end at 4 GiB, past the window's last page)
static struct { uint8_t* host; uint32_t address, length; } last_map, last_unmap;
static unsigned unmapped, map_calls;

static int host_map(void* ctx, uint32_t length, uint8_t** host, uint32_t* address)
{
	(void) ctx;
	map_calls++;
	if (length % CFM_PAGE_SIZE != 0)
	{
		printf("FAIL: the host is asked for a length of %u, not a multiple of the guest's page\n", length);
		atomic_fetch_add(&failures, 1);
		return 0;
	}
	if (force_at != 0)
	{
		// a map at a fixed guest address, on memory of its own (not the window): a defect that takes the map must not crash the test
		forced_size = (size_t) length + 2 * HOST_PAGE;
		forced = mmap(NULL, forced_size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
		if (forced == MAP_FAILED)
			return 0;
		*host = forced + (force_at & (HOST_PAGE - 1u));
		*address = force_at;
		last_map.host = *host;
		last_map.address = force_at;
		last_map.length = length;
		return 1;
	}
	if (force_end != 0)
	{
		const uint32_t at = (uint32_t) (force_end - length), base = at & ~(HOST_PAGE - 1u);
		// the window's pages are the host's: map from the page that holds `at`, and for a map that reaches 4 GiB only up to the last whole
		// host page (the open refuses it before it touches anything)
		const uint32_t to = force_end == (uint64_t) 1 << 32 ? 0xFFFFC000u : (uint32_t) force_end;
		if (force_end > (uint64_t) 1 << 32 || force_end < length || map(base, to - base) != G(base))
			return 0;
		*host = G(at);
		*address = at;
		last_map.host = *host;
		last_map.address = at;
		last_map.length = length;
		return 1;
	}
	if (map(next_at, length + HOST_PAGE) != G(next_at))
		return 0;
	*host = G(next_at + offset);
	*address = next_at + offset;
	last_map.host = *host;
	last_map.address = *address;
	last_map.length = length;
	next_at += (length + 2 * HOST_PAGE) & ~(HOST_PAGE - 1u);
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
	uint8_t* down = (uint8_t*) ((uintptr_t) host & ~(uintptr_t) (HOST_PAGE - 1u));
	mprotect(down, length + (size_t) (host - down), PROT_READ | PROT_WRITE);
	last_unmap.host = host;
	last_unmap.length = length;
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

// the message of an error says this: a refused address is named as an address, and why
static int says(const struct cfm_m68k_error* e, const char* part)
{
	char text[300];
	cfm_m68k_error_message(e, text, sizeof text);
	return strstr(text, part) != NULL;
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
	// a guest's mmap gives 4 KiB pieces: at each of the four offsets into a host page the region is moved inside a map that is
	// longer by the difference, the engine runs in it, and the host gets back exactly the map it gave
	for (uint32_t off = 0; off < HOST_PAGE; off += CFM_PAGE_SIZE)
	{
		char what[120];
		struct cfm_m68k mm;
		struct cfm_m68k_error e;
		uint32_t d0;
		enum cfm_m68k_status st;
		offset = off;
		setenv("DARLING_M68K_SLICE", "20000", 1);
		snprintf(what, sizeof what, "offset 0x%x: open", off);
		CHECK_CODE(cfm_m68k_open(&mm, &host, M68K_MODEL_68030, 0x10000, &e), CFM_M68K_OK, what);
		if (mm.ctx == NULL)
			continue;
		snprintf(what, sizeof what, "offset 0x%x: the region is aligned to the host's page, and inside the map", off);
		check(mm.region_address % HOST_PAGE == 0 && mm.region_address >= last_map.address
			&& mm.region_address + mm.region_length <= last_map.address + last_map.length
			&& mm.region == G(mm.region_address), what);
		snprintf(what, sizeof what, "offset 0x%x: the map is longer by the host page less the guest's", off);
		check(last_map.length == mm.region_length + HOST_PAGE - CFM_PAGE_SIZE, what);
		call_loop(&mm, &d0, &st);
		snprintf(what, sizeof what, "offset 0x%x: cfm_m68k_call runs in it (D0 is 200)", off);
		check(st == CFM_M68K_OK && d0 == 200, what);
		cfm_m68k_close(&mm);
		snprintf(what, sizeof what, "offset 0x%x: the host gets back the map it gave, not the aligned region", off);
		check(last_unmap.host == last_map.host && last_unmap.length == last_map.length, what);
	}
	offset = 0;
	// the 4 GiB end: a map that ends at the last page below the limit is taken, one that reaches 4 GiB only because of the extra length is
	// refused (the whole map must lie below it, or stack_top and the end of the region wrap), and is given back
	{
		struct cfm_m68k mm;
		struct cfm_m68k_error e;
		force_end = 0xFFFFF000u;
		CHECK_CODE(cfm_m68k_open(&mm, &host, M68K_MODEL_68030, 0x10000, &e), CFM_M68K_OK, "a map that ends at the last page below 4 GiB");
		if (mm.ctx != NULL)
		{
			check(mm.region_address + mm.region_length <= 0xFFFFF000u, "and its region lies below it");
			cfm_m68k_close(&mm);
		}
		const unsigned before4 = unmapped;
		force_end = (uint64_t) 1 << 32;
		check(cfm_m68k_open(&mm, &host, M68K_MODEL_68030, 0x10000, &e) == CFM_M68K_ERR_ADDRESS, "a map that ends at 4 GiB is refused (its region ends at 4 GiB too, with 16 KiB alignment)");
		check(e.value == last_map.address && says(&e, "does not end below 4 GiB"), "with the address of the map, and the reason, not a size");
		check(unmapped == before4 + 1 && last_unmap.host == last_map.host && last_unmap.length == last_map.length, "and given back, whole");
		force_end = 0;
		// a map that starts in the last pages and reaches past 4 GiB, though the region in it, moved to the host's page, would wrap to a
		// small address (a 32-bit sum): with the 16 KiB alignment, at 0xFFFFF000 the region starts at 0x100000000, which is 0 in 32 bits,
		// and at 0xFFFFD000 too; with 4 KiB nothing is moved, and the rows show the end check only
		static const uint32_t starts[] = { 0xFFFFF000u, 0xFFFFD000u };
		for (unsigned i = 0; i < 2; i++)
		{
			char what[140];
			const unsigned before5 = unmapped;
			memset(&e, 0, sizeof e); // an open that succeeds must not pass on the error of an earlier one
			force_at = starts[i];
			snprintf(what, sizeof what, "a map at 0x%X, whose end is past 4 GiB, is refused", starts[i]);
			check(cfm_m68k_open(&mm, &host, M68K_MODEL_68030, 0x10000, &e) == CFM_M68K_ERR_ADDRESS, what);
			snprintf(what, sizeof what, "the map at 0x%X is given back, whole", starts[i]);
			check(e.value == starts[i] && says(&e, "does not end below 4 GiB"), "with the address of the map, and the reason");
			check(unmapped == before5 + 1 && last_unmap.host == last_map.host && last_unmap.length == last_map.length, what);
			force_at = 0;
			if (mm.ctx != NULL)
				cfm_m68k_close(&mm); // a host that takes such a map is a defect, reported by the row above
			if (forced != NULL)
				munmap(forced, forced_size);
			forced = NULL;
		}
	}
	// a host that does not give even its own 4 KiB pages: refused, with the address, and the map given back
	struct cfm_m68k m;
	struct cfm_m68k_error err;
	const unsigned before = unmapped, pins = (unsigned) atomic_load(&pin_calls);
	offset = 0x123u;
	memset(&err, 0, sizeof err);
	check(cfm_m68k_open(&m, &host, M68K_MODEL_68030, 0x10000, &err) == CFM_M68K_ERR_ADDRESS && err.value == last_map.address, "a map at an address that is no 4 KiB page is refused, with the address");
	{
		char at[16];
		snprintf(at, sizeof at, "0x%08X", err.value);
		check(says(&err, at) && says(&err, "4 KiB page") && !says(&err, "bytes"), "and the message names it as an address, not as a size");
	}
	offset = 0;
	check(unmapped == before + 1 && last_unmap.host == last_map.host, "and given back");
	check((unsigned) atomic_load(&pin_calls) == pins, "and no engine was made on it");
	// the caller's own low memory and stubs are pinned by host pages too
	struct cfm_m68k_config cfg = { .model = M68K_MODEL_68030, .stack_size = 0x10000, .lowmem = REGION_AT + 0x1000u };
	memset(&err, 0, sizeof err);
	check(cfm_m68k_open_config(&m, &host, &cfg, &err) == CFM_M68K_ERR_ADDRESS && err.value == cfg.lowmem, "a low memory at a 4 KiB address is refused");
	check(says(&err, "0x10001000") && says(&err, "low memory") && !says(&err, "bytes"), "and the message names the address and the low memory");
	cfg.lowmem = 0;
	cfg.stubs = REGION_AT + 0x2000u;
	cfg.nstubs = 512;
	memset(&err, 0, sizeof err);
	check(cfm_m68k_open_config(&m, &host, &cfg, &err) == CFM_M68K_ERR_ADDRESS && err.value == cfg.stubs, "and stubs at an 8 KiB address");
	check(says(&err, "0x10002000") && says(&err, "stubs"), "with the stubs named in the message");
	check(unmapped == before + 3, "both given back");
	// the caller's memory must end below 4 GiB, and is refused before the host is asked for anything or the engine pins anything: the
	// alignment check comes after the map, so a row that stays red without a map proves the range check itself
	{
		const unsigned maps = map_calls, pins2 = (unsigned) atomic_load(&pin_calls);
		static uint8_t scratch[0x10000]; // where a check that is missing would write the stubs, so that the row fails by its check and not by a crash
		struct cfm_m68k_config c2 = { .model = M68K_MODEL_68030, .stack_size = 0x10000, .lowmem = 0xFFFFC000u, .stubs_host = scratch };

		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == c2.lowmem, "a low memory whose 64 KiB pass 4 GiB is refused, with its address");
		check(says(&err, "0xFFFFC000") && says(&err, "low memory") && says(&err, "4 GiB") && !says(&err, "bytes"), "and the message says which address and why");
		c2.lowmem = 0xFFFF4000u; // counted 16 KiB too short, 0xC000 bytes, it would end exactly at 4 GiB and pass
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == c2.lowmem, "a low memory that passes 4 GiB by one page is refused");
		c2.lowmem = 0;
		c2.stubs = 0x00D01000u; // the bytes of 0x80000100 stubs wrap in 32 bits to 0x202 and would pass; the alignment check would refuse it, but after a map
		c2.nstubs = 0x80000100u;
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == c2.stubs && says(&err, "4 GiB"), "a count of stubs whose bytes wrap 32 bits is refused by the range");
		check(map_calls == maps, "without a map (the range check, not the alignment one)");
		c2.lowmem = 0;
		c2.stubs = 0xFFFFC000u; // aligned; 0x4000 stubs and the word after them end at 4 GiB + 2
		c2.nstubs = 0x4000;
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == c2.stubs, "stubs whose last word passes 4 GiB are refused, with their address");
		check(says(&err, "0xFFFFC000") && says(&err, "stubs") && says(&err, "4 GiB"), "and the message says which address and why");
		check(map_calls == maps, "and the host was not asked for a map for either");
		check((unsigned) atomic_load(&pin_calls) == pins2, "nor was anything pinned");
		c2.nstubs = 0x2000; // the stubs fit, the word after the last (the engine's prefetch) does not
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == c2.stubs, "stubs that fit, but not the word after the last, are refused");
		check(map_calls == maps, "without a map");
		// below 0x10000 the engine keeps its own memory: refused in the open, with the address and the reason, before any map
		c2.stubs = 0;
		c2.nstubs = 0;
		c2.lowmem = 0x4000u;
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == 0x4000u && says(&err, "0x00004000") && says(&err, "below 0x10000"), "a low memory below 0x10000 is refused, with its address and the reason");
		c2.lowmem = 0;
		c2.stubs = 0x4000u;
		c2.nstubs = 512;
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_ERR_ADDRESS && err.value == 0x4000u && says(&err, "stubs") && says(&err, "below 0x10000"), "and stubs below 0x10000");
		check(map_calls == maps, "without a map");
		// and 0x10000 itself is taken (its memory is mapped for the pins of the shim)
		check(map(0x10000u, 0x10000u) == G(0x10000u), "the memory at 0x10000 is mapped for the next two rows");
		c2.stubs = 0;
		c2.nstubs = 0;
		c2.lowmem = 0x10000u;
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_OK, "a low memory at 0x10000 is taken");
		cfm_m68k_close(&m);
		c2.lowmem = 0;
		c2.stubs = 0x10000u;
		c2.nstubs = 512;
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_OK, "and stubs at 0x10000");
		cfm_m68k_close(&m);
		// the limit itself: a low memory that ends exactly at 4 GiB and stubs whose last word does, are taken (the engine opens: the shim
		// pins nothing at open), and closed again
		c2.stubs = 0;
		c2.nstubs = 0;
		c2.lowmem = 0xFFFF0000u;
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_OK, "a low memory that ends exactly at 4 GiB is taken");
		cfm_m68k_close(&m);
		c2.lowmem = 0;
		c2.stubs = 0xFFFFC000u;
		c2.nstubs = 0x1FFF; // 0x2000 words end at 4 GiB
		memset(&err, 0, sizeof err);
		check(cfm_m68k_open_config(&m, &host, &c2, &err) == CFM_M68K_OK, "and stubs whose last word ends exactly at 4 GiB neither are refused");
		cfm_m68k_close(&m);
	}
}

int main(void)
{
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
