/* SPDX-License-Identifier: GPL-3.0-only */
/* The section layout of LaunchCFMApp (cfm_layout.c) against a fake host: page rounding in 64 bits, the
   alignment limit (GUESS L7), one region per section and the protection by kind after relocation (GUESS L10). */
#include "cfm_layout.h"
#include "cfm_test.h"

#define MAXCALLS 8

/* a host that hands out regions at consecutive guest addresses from next, and records what it was asked */
struct fake {
	uint32_t next;
	unsigned map_calls, protect_calls, flush_calls;
	int fail_map_at, fail_protect_at;  /* call index (0-based) that fails, -1 for none */
	int null_host;    /* succeed but hand back no host pointer */
	int force_address;                 /* from call index force_from on, return forced instead of the next address */
	unsigned force_from;
	uint32_t forced;
	uint32_t map_len[MAXCALLS], map_addr[MAXCALLS];
	uint8_t *prot_host[MAXCALLS];
	uint32_t prot_len[MAXCALLS];
	unsigned prot_val[MAXCALLS];
	uint32_t flush_addr[MAXCALLS], flush_len[MAXCALLS];
	unsigned protects_before_flush[MAXCALLS];  /* protect calls made when the flush came */
};

static void fake_init(struct fake *f)
{
	memset(f, 0, sizeof *f);
	f->next = 0x10000000u;
	f->fail_map_at = f->fail_protect_at = -1;
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->map_calls++;

	if ((int)n == f->fail_map_at)
		return 0;
	*address = f->force_address && n >= f->force_from ? f->forced : f->next;
	if (f->null_host) {
		*host = NULL;
		return 1;
	}
	f->next += length + CFM_PAGE_SIZE;  /* a guard page between regions */
	*host = (uint8_t *)(uintptr_t)(0x100000u * (n + 1));  /* only compared, never dereferenced */
	if (n < MAXCALLS) {
		f->map_len[n] = length; f->map_addr[n] = *address;
	}
	return 1;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;
	unsigned n = f->protect_calls++;

	if ((int)n == f->fail_protect_at)
		return 0;
	if (n < MAXCALLS) {
		f->prot_host[n] = host; f->prot_len[n] = length; f->prot_val[n] = prot;
	}
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;
	unsigned n = f->flush_calls++;

	if (n < MAXCALLS) {
		f->flush_addr[n] = address; f->flush_len[n] = length; f->protects_before_flush[n] = f->protect_calls;
	}
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f; h.map = fake_map; h.protect = fake_protect; h.flush = fake_flush;

	return h;
}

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

/* hosts and sections for up to 8 sections, prefilled with junk that a correct map overwrites */
struct out {
	uint8_t *hosts[8];
	struct pef_reloc_section sections[8];
};

static void out_junk(struct out *o)
{
	unsigned i;

	for (i = 0; i < 8; i++) {
		o->hosts[i] = (uint8_t *)(uintptr_t)0xDEAD0000u;
		memset(&o->sections[i], 0, sizeof o->sections[i]);
		o->sections[i].address = 0xDEADBEEFu;
	}
}

static void test_map(void)
{
	/* code 100, data 5000 (two pages), empty data, pattern data 1, constant 8200 (three pages),
	   executable data 4096, then a loader that claims a size and an alignment no mapped section could
	   have and a traceback section of a sane size: neither is instantiated, so neither is mapped or checked */
	static const struct spec specs[] = {
		{ PEF_SECTION_CODE, 100, 100, 2 }, { PEF_SECTION_UNPACKED_DATA, 5000, 40, 12 },
		{ PEF_SECTION_UNPACKED_DATA, 0, 0, 2 }, { PEF_SECTION_PATTERN_DATA, 1, 0, 2 },
		{ PEF_SECTION_CONSTANT, 8200, 8200, 2 }, { PEF_SECTION_EXECUTABLE_DATA, 4096, 4096, 2 },
		{ PEF_SECTION_LOADER, 0xFFFFFFFFu, 0, 13 }, { PEF_SECTION_TRACEBACK, 100, 0, 2 },
	};
	uint8_t b[32768];
	struct pef_container c;
	struct fake f;
	struct cfm_host h;
	struct out o;
	struct cfm_error e;
	unsigned i;

	CHECK("container", pef_open(b, build_container(b, sizeof b, specs, 8), &c) == PEF_OK);
	fake_init(&f);
	h = host_of(&f);
	out_junk(&o);
	memset(&e, 0xAA, sizeof e);
	CHECK("maps", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_OK);
	CHECK("one region per section that has a size: 5", f.map_calls == 5);
	CHECK("lengths are whole pages", f.map_len[0] == 4096 && f.map_len[1] == 8192 && f.map_len[2] == 4096
		&& f.map_len[3] == 12288 && f.map_len[4] == 4096);
	CHECK("sections 0, 1, 3, 4, 5 got the regions in order", o.sections[0].address == f.map_addr[0]
		&& o.sections[1].address == f.map_addr[1] && o.sections[3].address == f.map_addr[2]
		&& o.sections[4].address == f.map_addr[3] && o.sections[5].address == f.map_addr[4]);
	CHECK("their hosts are the host's", o.hosts[0] == (uint8_t *)(uintptr_t)0x100000u
		&& o.hosts[1] == (uint8_t *)(uintptr_t)0x200000u && o.hosts[3] == (uint8_t *)(uintptr_t)0x300000u
		&& o.hosts[4] == (uint8_t *)(uintptr_t)0x400000u && o.hosts[5] == (uint8_t *)(uintptr_t)0x500000u);
	CHECK("the empty section got no region and no address", o.hosts[2] == NULL && o.sections[2].address == 0);
	CHECK("the loader and traceback sections got none either", o.hosts[6] == NULL && o.hosts[7] == NULL
		&& o.sections[6].address == 0 && o.sections[7].address == 0);
	for (i = 0; i + 1 < 5; i++)
		if (f.map_addr[i + 1] < f.map_addr[i] + f.map_len[i])
			break;
	CHECK("regions do not overlap", i == 4);
	for (i = 0; i < 8; i++)
		if (o.sections[i].address % CFM_PAGE_SIZE != 0)
			break;
	CHECK("addresses are page aligned", i == 8);
	CHECK("nothing was protected by mapping", f.protect_calls == 0);
}

/* the checks run over every section before the first map: a bad third section means no map call at all */
static void test_map_validates_first(void)
{
	static const struct spec bad_align[] = { { PEF_SECTION_UNPACKED_DATA, 10, 0, 2 },
		{ PEF_SECTION_UNPACKED_DATA, 10, 0, 2 }, { PEF_SECTION_UNPACKED_DATA, 10, 0, 13 } };
	static const struct spec too_big[] = { { PEF_SECTION_UNPACKED_DATA, 10, 0, 2 },
		{ PEF_SECTION_UNPACKED_DATA, 0xFFFFFFFFu, 0, 2 } };
	static const struct spec edge[] = { { PEF_SECTION_UNPACKED_DATA, 0xFFFFF000u, 0, 2 } };
	uint8_t b[1024];
	struct pef_container c;
	struct fake f;
	struct cfm_host h;
	struct out o;
	struct cfm_error e;

	CHECK("container", pef_open(b, build_container(b, sizeof b, bad_align, 3), &c) == PEF_OK);
	fake_init(&f); h = host_of(&f); out_junk(&o);
	CHECK("alignment 13 is refused", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_ERR_ALIGNMENT);
	CHECK("the error names section 2 and the exponent", e.status == CFM_ERR_ALIGNMENT && e.section == 2
		&& e.value == 13);
	CHECK("nothing was mapped", f.map_calls == 0);

	CHECK("container", pef_open(b, build_container(b, sizeof b, too_big, 2), &c) == PEF_OK);
	fake_init(&f); h = host_of(&f); out_junk(&o);
	CHECK("total_size 0xFFFFFFFF is refused", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_ERR_TOO_BIG);
	CHECK("the error names section 1 and 2^32", e.status == CFM_ERR_TOO_BIG && e.section == 1
		&& e.value == 0x100000000ull);
	CHECK("nothing was mapped", f.map_calls == 0);

	CHECK("container", pef_open(b, build_container(b, sizeof b, edge, 1), &c) == PEF_OK);
	fake_init(&f); f.force_address = 1; f.forced = 0x1000u; h = host_of(&f); out_junk(&o);
	CHECK("a 0xFFFFF000 section is mapped whole, at 0x1000 it ends exactly at 2^32",
		cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_OK && f.map_calls == 1
		&& f.map_len[0] == 0xFFFFF000u);
}

static void test_map_failures(void)
{
	static const struct spec specs[] = { { PEF_SECTION_UNPACKED_DATA, 10, 0, 2 }, { PEF_SECTION_UNPACKED_DATA, 10, 0, 2 } };
	uint8_t b[1024];
	struct pef_container c;
	struct fake f;
	struct cfm_host h;
	struct out o;
	struct cfm_error e;
	char msg[200];

	CHECK("container", pef_open(b, build_container(b, sizeof b, specs, 2), &c) == PEF_OK);

	fake_init(&f); f.fail_map_at = 1; h = host_of(&f); out_junk(&o);
	memset(&e, 0xAA, sizeof e);  /* an error nobody zeroed must not leak its bytes into the message */
	CHECK("a failing map is CFM_ERR_MAP", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_ERR_MAP);
	cfm_error_message(&e, msg, sizeof msg);
	CHECK("a host with no map_failure leaves the detail empty, so the message ends at the section",
		e.detail[0] == '\0' && strcmp(msg, "cannot map 4096 bytes for section 1") == 0);
	CHECK("the error names the section and the length", e.status == CFM_ERR_MAP && e.section == 1 && e.value == 4096
		&& f.map_calls == 2);

	fake_init(&f); f.null_host = 1; h = host_of(&f); out_junk(&o);
	CHECK("a map that succeeds without a host pointer is a failed map", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e)
		== CFM_ERR_MAP && e.section == 0);

	fake_init(&f); f.force_address = 1; f.force_from = 1; f.forced = 0x10000800u; h = host_of(&f); out_junk(&o);
	CHECK("an unaligned region is refused", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_ERR_ADDRESS
		&& e.section == 1 && e.value == 0x10000800u);

	fake_init(&f); f.force_address = 1; f.forced = 0xFFFFF000u; h = host_of(&f); out_junk(&o);
	CHECK("a one-page region that ends at 2^32 is fine", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_OK);

	fake_init(&f); f.force_address = 1; f.forced = 0xFFFFF000u; h = host_of(&f); out_junk(&o);
	{
		static const struct spec two_pages[] = { { PEF_SECTION_UNPACKED_DATA, 4097, 0, 2 } };

		CHECK("container", pef_open(b, build_container(b, sizeof b, two_pages, 1), &c) == PEF_OK);
		CHECK("a two-page region that runs past 2^32 is refused", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e)
			== CFM_ERR_ADDRESS && e.section == 0);
	}
}

static void test_protect(void)
{
	static const struct spec specs[] = {
		{ PEF_SECTION_CODE, 100, 100, 2 }, { PEF_SECTION_UNPACKED_DATA, 5000, 40, 2 },
		{ PEF_SECTION_UNPACKED_DATA, 0, 0, 2 }, { PEF_SECTION_PATTERN_DATA, 1, 0, 2 },
		{ PEF_SECTION_CONSTANT, 8200, 8200, 2 }, { PEF_SECTION_CODE, 0, 0, 2 },
		{ PEF_SECTION_EXECUTABLE_DATA, 4096, 4096, 2 },
	};
	uint8_t b[32768];
	struct pef_container c;
	struct fake f;
	struct cfm_host h;
	struct out o;
	struct cfm_error e;

	CHECK("container", pef_open(b, build_container(b, sizeof b, specs, 7), &c) == PEF_OK);
	fake_init(&f); h = host_of(&f); out_junk(&o);
	CHECK("maps", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_OK);
	CHECK("protects", cfm_protect_sections(&c, &h, o.hosts, o.sections, &e) == CFM_OK);
	CHECK("three regions were protected: code, constant, executable data", f.protect_calls == 3);
	CHECK("code: whole page, read and execute", f.prot_host[0] == o.hosts[0] && f.prot_len[0] == 4096
		&& f.prot_val[0] == (CFM_PROT_READ | CFM_PROT_EXEC));
	CHECK("constant: three pages, read", f.prot_host[1] == o.hosts[4] && f.prot_len[1] == 12288
		&& f.prot_val[1] == CFM_PROT_READ);
	CHECK("executable data: one page, read, write and execute", f.prot_host[2] == o.hosts[6]
		&& f.prot_len[2] == 4096 && f.prot_val[2] == (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC));
	CHECK("the two executable regions were flushed over their whole length, the constant one was not",
		f.flush_calls == 2 && f.flush_addr[0] == o.sections[0].address && f.flush_len[0] == 4096
		&& f.flush_addr[1] == o.sections[6].address && f.flush_len[1] == 4096);
	CHECK("each flush came right before the protect of its own region, never after it",
		f.protects_before_flush[0] == 0 && f.protects_before_flush[1] == 2);

	fake_init(&f); f.fail_protect_at = 1; h = host_of(&f);
	CHECK("a failing protect is CFM_ERR_PROTECT", cfm_protect_sections(&c, &h, o.hosts, o.sections, &e) == CFM_ERR_PROTECT);
	CHECK("naming the section (4, the constant)", e.status == CFM_ERR_PROTECT && e.section == 4);

	fake_init(&f); h = host_of(&f); h.flush = NULL;
	CHECK("a host with no flush cannot make code executable: CFM_ERR_PROTECT for the first code section, nothing protected",
		cfm_protect_sections(&c, &h, o.hosts, o.sections, &e) == CFM_ERR_PROTECT && e.section == 0 && f.protect_calls == 0);

	{
		static const struct spec data_only[] = { { PEF_SECTION_UNPACKED_DATA, 100, 40, 2 }, { PEF_SECTION_CONSTANT, 8200, 8200, 2 } };

		CHECK("container", pef_open(b, build_container(b, sizeof b, data_only, 2), &c) == PEF_OK);
		fake_init(&f); h = host_of(&f); h.flush = NULL; out_junk(&o);
		CHECK("maps", cfm_map_sections(&c, &h, NULL, o.hosts, o.sections, &e) == CFM_OK);
		CHECK("a fragment with no executable section needs no flush", cfm_protect_sections(&c, &h, o.hosts, o.sections, &e)
			== CFM_OK && f.protect_calls == 1 && f.flush_calls == 0);
	}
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
	e.status = CFM_ERR_MAP; e.section = 3; e.value = 8192;
	CHECK("map message", (cfm_error_message(&e, buf, sizeof buf), strcmp(buf, "cannot map 8192 bytes for section 3") == 0));
	e.status = CFM_ERR_ADDRESS; e.value = 0x1000a800u;
	CHECK("address message", (cfm_error_message(&e, buf, sizeof buf), strcmp(buf,
		"section 3 was mapped at 0x1000a800, unaligned or not wholly below 4 GiB") == 0));
	e.status = CFM_ERR_PROTECT;
	CHECK("protect message", (cfm_error_message(&e, buf, sizeof buf), strcmp(buf,
		"cannot set the protection of section 3") == 0));
	e.status = CFM_ERR_TOO_BIG;
	CHECK("a short buffer is cut, not overrun", (cfm_error_message(&e, buf, 5), strlen(buf) == 4));
	CHECK("every status has a name", strcmp(cfm_status_string(CFM_OK), "ok") == 0
		&& strcmp(cfm_status_string(CFM_ERR_ALIGNMENT), "alignment") == 0
		&& strcmp(cfm_status_string(CFM_ERR_TOO_BIG), "too-big") == 0
		&& strcmp(cfm_status_string(CFM_ERR_MAP), "map") == 0
		&& strcmp(cfm_status_string(CFM_ERR_ADDRESS), "address") == 0
		&& strcmp(cfm_status_string(CFM_ERR_PROTECT), "protect") == 0
		&& strcmp(cfm_status_string((enum cfm_status)99), "unknown") == 0);
}

int main(void)
{
	test_region_length();
	test_prot();
	test_map();
	test_map_validates_first();
	test_map_failures();
	test_protect();
	test_messages();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
