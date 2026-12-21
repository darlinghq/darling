/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_prepare (cfm_launch.c) on the fixtures of tests/ppc-cfm against a fake host that backs every region
   with real memory: hello and the variants prepare or fail the way the design's section 5 says, and the
   refusals before any region is mapped map nothing. Expected words are typed here, not read from fixture.h. */
#include "cfm_launch.h"
#include "cfm_test.h"

#include <stdlib.h>

#include "fixture.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define CARBONCORE \
	"/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"
#define REGION_AT 0x10000000u
#define TVECT_AT 0x30000000u
#define WRITE_AT 0x5000u
#define CAP FX_MAX

struct fake {
	uint32_t next;
	unsigned map_calls, protect_calls, open_calls, lookup_calls, tvect_calls;
	const char *write_in;  /* the image that has write (libSystem by default) */
	const char *also_write_in;  /* a second image that has a write of its own, at WRITE_AT + 4 */
	const char *fail_open;  /* the one image that cannot be opened */
	int fail_map_at, fail_protect_at, fail_tvect;  /* call index (0-based) that fails, -1 for none */
	uint8_t *mem[8];
	uint32_t map_len[8], map_addr[8];
	uint8_t *prot_host[8];
	uint32_t prot_len[8];
	unsigned prot_val[8];
	const char *lookup_path, *lookup_name;
	uint8_t tvect[4][8];
};

static const uint8_t zeros[8192];  /* stands in for a region that was never mapped, so a check can fail, not crash */

static void fake_init(struct fake *f)
{
	unsigned i;

	memset(f, 0, sizeof *f);
	f->next = REGION_AT;
	f->write_in = LIBSYSTEM;
	f->fail_map_at = f->fail_protect_at = -1;
	for (i = 0; i < 8; i++)
		f->mem[i] = (uint8_t *)zeros;
}

static void fake_release(struct fake *f)
{
	unsigned i;

	for (i = 0; i < f->map_calls && i < 8; i++)
		if (f->mem[i] != zeros)
			free(f->mem[i]);
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->map_calls++;

	if ((int)n == f->fail_map_at || n >= 8)
		return 0;
	*host = f->mem[n] = calloc(length, 1);
	*address = f->next;
	f->map_len[n] = length; f->map_addr[n] = f->next;
	f->next += length + CFM_PAGE_SIZE;
	return *host != NULL;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;
	unsigned n = f->protect_calls++;

	if ((int)n == f->fail_protect_at)
		return 0;
	if (n < 8) {
		f->prot_host[n] = host; f->prot_len[n] = length; f->prot_val[n] = prot;
	}
	return 1;
}

static int fake_open(void *ctx, const char *path)
{
	struct fake *f = ctx;

	f->open_calls++;
	return (strcmp(path, LIBSYSTEM) == 0 || strcmp(path, CARBONCORE) == 0)
		&& (f->fail_open == NULL || strcmp(path, f->fail_open) != 0);
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	struct fake *f = ctx;

	f->lookup_calls++;
	f->lookup_path = path; f->lookup_name = name;
	if (strcmp(name, "write") != 0)
		return 0;
	if (strcmp(path, f->write_in) == 0)
		*address = WRITE_AT;
	else if (f->also_write_in != NULL && strcmp(path, f->also_write_in) == 0)
		*address = WRITE_AT + 4;
	else
		return 0;
	return 1;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->tvect_calls++;

	if (f->fail_tvect || n >= 4)
		return 0;
	*host = f->tvect[n];
	*address = TVECT_AT + 8 * n;
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f; h.map = fake_map; h.protect = fake_protect; h.open_library = fake_open;
	h.lookup = fake_lookup; h.alloc_tvect = fake_tvect; h.flush = fake_flush;
	return h;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* the junk that a failing cfm_prepare must leave alone */
static void frag_junk(struct cfm_fragment *fr)
{
	memset(fr, 0, sizeof *fr);
	fr->entries.main.address = 0xDEADBEEFu;
}

struct run {
	struct fake f;
	struct cfm_host h;
	struct cfm_fragment fr;
	struct cfm_error e;
	uint8_t file[CAP];
	size_t len;
	enum cfm_status st;
};

static void go(struct run *r, const char *fixture)
{
	fake_init(&r->f);
	r->h = host_of(&r->f);
	frag_junk(&r->fr);
	memset(&r->e, 0xAA, sizeof r->e);
	r->len = fixture_build(fixture, r->file, sizeof r->file);
	r->st = cfm_prepare(r->file, r->len, &r->h, &r->fr, &r->e);
}

static void test_hello(void)
{
	struct run r;
	const uint8_t *code, *data;

	go(&r, "hello");
	CHECK("hello prepares", r.st == CFM_OK);
	CHECK("two regions, one page each, in section order", r.f.map_calls == 2 && r.f.map_len[0] == 4096
		&& r.f.map_len[1] == 4096 && r.f.map_addr[0] == REGION_AT && r.f.map_addr[1] == REGION_AT + 0x2000);
	code = r.f.mem[0]; data = r.f.mem[1];
	CHECK("the code is copied", be32(code) == 0x7C0802A6 && be32(code + 92) == 0x4E800020);
	CHECK("the main vector is {code, data}", be32(data) == REGION_AT && be32(data + 4) == REGION_AT + 0x2000);
	CHECK("TOC slot 0 is the address of a vector, not of write", be32(data + 8) == TVECT_AT);
	CHECK("that vector is {write, 0}", be32(r.f.tvect[0]) == WRITE_AT && be32(r.f.tvect[0] + 4) == 0
		&& r.f.tvect_calls == 1);
	CHECK("TOC slot 1 points at the message", be32(data + 12) == REGION_AT + 0x2000 + 16);
	CHECK("the message", memcmp(data + 16, "hello from PEF\n", 15) == 0);
	CHECK("StdCLib was opened once and write looked up in libSystem by its bare name", r.f.open_calls == 1
		&& r.f.lookup_calls == 1 && strcmp(r.f.lookup_path, LIBSYSTEM) == 0 && strcmp(r.f.lookup_name, "write") == 0);
	CHECK("main is the vector at the start of the data region, init and term are absent", r.fr.entries.main.present
		&& r.fr.entries.main.address == REGION_AT + 0x2000 && !r.fr.entries.init.present
		&& !r.fr.entries.term.present);
	CHECK("only the code region was protected, read and execute", r.f.protect_calls == 1 && r.f.prot_host[0] == code
		&& r.f.prot_len[0] == 4096 && r.f.prot_val[0] == (CFM_PROT_READ | CFM_PROT_EXEC));
	fake_release(&r.f);
}

/* The code of a prepared fragment is the program's own code (cfm_launch_in_code, which the vertical retrace tasks ask to know whether the
   program can be interrupted at a point); its data and the guest addresses around it are not, and a released fragment's code is not. */
static void test_code_ranges(void)
{
	struct run r;

	CHECK("before any fragment, no address is the program's code", !cfm_launch_in_code(REGION_AT) && !cfm_launch_in_code(0));
	go(&r, "hello");
	CHECK("hello's code section (96 bytes) is the program's code, first and last byte", cfm_launch_in_code(REGION_AT)
		&& cfm_launch_in_code(REGION_AT + 95));
	CHECK("the byte after the code, the byte before it and the data section are not", !cfm_launch_in_code(REGION_AT + 96)
		&& !cfm_launch_in_code(REGION_AT - 1) && !cfm_launch_in_code(REGION_AT + 0x2000));
	cfm_fragment_free(&r.fr);
	CHECK("a released fragment's code is not the program's code any more", !cfm_launch_in_code(REGION_AT)
		&& !cfm_launch_in_code(REGION_AT + 95));
	fake_release(&r.f);
}

static void test_lifecycle(const char *name)
{
	struct run r;

	go(&r, name);
	CHECK("prepares", r.st == CFM_OK);
	CHECK("code 288 and data 48 bytes are a page each", r.f.map_calls == 2 && r.f.map_len[0] == 4096
		&& r.f.map_len[1] == 4096);
	CHECK("main, init and term are the vectors at +0, +8 and +16 of the data region", r.fr.entries.main.present
		&& r.fr.entries.main.address == REGION_AT + 0x2000 && r.fr.entries.init.present
		&& r.fr.entries.init.address == REGION_AT + 0x2008 && r.fr.entries.term.present
		&& r.fr.entries.term.address == REGION_AT + 0x2010);
	CHECK("their vectors point into the code region", be32(r.f.mem[1] + 8) == REGION_AT + 96
		&& be32(r.f.mem[1] + 16) == REGION_AT + 192);
	fake_release(&r.f);
}

static void test_import_failures(void)
{
	struct run r;
	char msg[200];

	go(&r, "missing-lib");
	CHECK("missing-lib fails in libpef", r.st == CFM_ERR_PEF && r.e.status == CFM_ERR_PEF
		&& r.e.pef == PEF_ERR_IMPORT_LIBRARY);
	CHECK("naming the library", r.e.miss.reason == CFM_MISS_LIBRARY && strcmp(r.e.miss.library, "NoSuchLib") == 0);
	CHECK("the message says so", (cfm_error_message(&r.e, msg, sizeof msg), strcmp(msg,
		"imported library not found: library \"NoSuchLib\" has no Mach-O mapping") == 0));
	CHECK("nothing was protected, the fragment is untouched", r.f.protect_calls == 0
		&& r.fr.entries.main.address == 0xDEADBEEFu && r.f.lookup_calls == 0);
	fake_release(&r.f);

	go(&r, "missing-sym");
	CHECK("missing-sym fails in libpef", r.st == CFM_ERR_PEF && r.e.pef == PEF_ERR_IMPORT_SYMBOL);
	CHECK("naming the symbol, its library and class", r.e.miss.reason == CFM_MISS_SYMBOL
		&& strcmp(r.e.miss.library, "StdCLib") == 0 && strcmp(r.e.miss.symbol, "nosuch") == 0
		&& r.e.miss.symbol_class == 2);
	CHECK("the message says so", (cfm_error_message(&r.e, msg, sizeof msg), strcmp(msg,
		"imported symbol not found: symbol \"nosuch\" not found in \"StdCLib\" (class 2)") == 0));
	CHECK("no region is protected, the fragment is untouched", r.f.protect_calls == 0
		&& r.fr.entries.main.address == 0xDEADBEEFu);
	fake_release(&r.f);

	go(&r, "weak-lib");
	CHECK("weak-lib prepares", r.st == CFM_OK);
	CHECK("the library was never opened and nothing was looked up or allocated", r.f.open_calls == 0
		&& r.f.lookup_calls == 0 && r.f.tvect_calls == 0);
	CHECK("its TOC slot is 0, the other relocations applied", be32(r.f.mem[1] + 8) == 0
		&& be32(r.f.mem[1]) == REGION_AT && be32(r.f.mem[1] + 12) == REGION_AT + 0x2000 + 16);
	fake_release(&r.f);

	go(&r, "hello");
	fake_release(&r.f);
	fake_init(&r.f); r.f.fail_tvect = 1; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("no memory for a vector is CFM_ERR_MEMORY, not an import error", r.st == CFM_ERR_MEMORY
		&& r.e.miss.reason == CFM_MISS_MEMORY && r.fr.entries.main.address == 0xDEADBEEFu);
	CHECK("the message names the symbol", (cfm_error_message(&r.e, msg, sizeof msg), strcmp(msg,
		"out of memory: no memory for the transition vector of symbol \"write\" in \"StdCLib\"") == 0));
	fake_release(&r.f);

	/* the same, with the symbol weak (its flag byte is the top byte of the symbol word at 256 + 80): pef_prepare
	   alone would take the 0 for an unresolved weak import and succeed */
	r.file[256 + 80] |= 0x80;
	{
		struct pef_container c;
		struct pef_loader l;
		struct pef_import_symbol sym;

		CHECK("the patched symbol is weak", pef_open(r.file, r.len, &c) == PEF_OK && pef_loader_open(&c, &l) == PEF_OK
			&& pef_loader_symbol(&l, 0, &sym) == PEF_OK && sym.weak);
	}
	fake_init(&r.f); r.f.fail_tvect = 1; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a weak symbol whose vector cannot be allocated still fails", r.st == CFM_ERR_MEMORY
		&& r.fr.entries.main.address == 0xDEADBEEFu && r.f.protect_calls == 0);
	fake_release(&r.f);

	fake_init(&r.f); r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("and a weak symbol that is found prepares like any other", r.st == CFM_OK
		&& be32(r.f.mem[1] + 8) == TVECT_AT);
	fake_release(&r.f);

	/* a symbol of the StdCLib runtime (cfm_stdclib.h) that cannot be installed is as fatal when it is weak: the third
	   map of the run is the runtime's code page */
	fake_init(&r.f); r.f.fail_map_at = 2; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.len = fx_hello(r.file, "StdCLib", "longjmp", 0);
	r.file[256 + 80] |= 0x80;
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a weak runtime symbol that cannot be installed still fails", r.st == CFM_ERR_MEMORY
		&& r.e.miss.reason == CFM_MISS_RUNTIME && r.fr.entries.main.address == 0xDEADBEEFu && r.f.protect_calls == 0);
	CHECK("the message names the symbol", (cfm_error_message(&r.e, msg, sizeof msg), strcmp(msg,
		"out of memory: could not set up the runtime for symbol \"longjmp\" in \"StdCLib\"") == 0));
	fake_release(&r.f);
}

/* hello imports write from a library of the table that has several images: cfm_prepare takes the first image's
   write, falls through to the next, and fails with the image named when one does not open. MathLib's name fits the
   fixture's string room. */
static void test_library_groups(void)
{
	struct run r;
	char msg[200];

	fake_init(&r.f); r.f.write_in = CARBONCORE; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.len = fx_hello(r.file, "MathLib", "write", 0);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a symbol that only MathLib's second image has resolves", r.st == CFM_OK && r.f.open_calls == 2
		&& r.f.lookup_calls == 2 && strcmp(r.f.lookup_path, CARBONCORE) == 0 && be32(r.f.tvect[0]) == WRITE_AT);
	fake_release(&r.f);

	fake_init(&r.f); r.f.also_write_in = CARBONCORE; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a symbol in both images is taken from the first", r.st == CFM_OK && r.f.lookup_calls == 1
		&& be32(r.f.tvect[0]) == WRITE_AT);
	fake_release(&r.f);

	fake_init(&r.f); r.f.fail_open = CARBONCORE; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("an image that does not open is an unfound library", r.st == CFM_ERR_PEF && r.e.pef == PEF_ERR_IMPORT_LIBRARY
		&& r.e.miss.reason == CFM_MISS_LOAD && r.f.lookup_calls == 0 && r.f.protect_calls == 0
		&& r.fr.entries.main.address == 0xDEADBEEFu);
	CHECK("whose message names the image and the library", (cfm_error_message(&r.e, msg, sizeof msg), strstr(msg,
		"image \"" CARBONCORE "\" of library \"MathLib\" could not be loaded") != NULL));
	fake_release(&r.f);

	fake_init(&r.f); r.f.fail_open = CARBONCORE; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.len = fx_hello(r.file, "MathLib", "write", FX_LIB_WEAK);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a weak library whose second image does not open prepares", r.st == CFM_OK && r.f.lookup_calls == 0
		&& r.f.tvect_calls == 0);
	CHECK("and its TOC slot is 0", be32(r.f.mem[1] + 8) == 0);
	fake_release(&r.f);
}

/* hello with bytes of its container replaced, to reach the refusals that come before any region is mapped:
   the container's architecture tag is at 8; section 1 (data) has its header at 68, totalSize at 76 and
   alignment at 94; the loader starts at 256 and its first word is mainSection */
static void patched(const char *what, size_t at, const char *bytes, size_t n, enum cfm_status want,
	uint32_t section, const char *text)
{
	struct run r;
	char msg[200];

	fake_init(&r.f);
	r.h = host_of(&r.f);
	frag_junk(&r.fr);
	r.len = fixture_build("hello", r.file, sizeof r.file);
	memcpy(r.file + at, bytes, n);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK(what, r.st == want && r.e.status == want);
	CHECK("naming the section", r.e.section == section);
	CHECK("no region was mapped and the fragment is untouched", r.f.map_calls == 0
		&& r.fr.entries.main.address == 0xDEADBEEFu);
	CHECK("the message", (cfm_error_message(&r.e, msg, sizeof msg), strcmp(msg, text) == 0));
	fake_release(&r.f);
}

static void test_refusals(void)
{
	patched("a CFM-68K container is refused", 8, "m68k", 4, CFM_ERR_ARCH, 0,
		"CFM-68K fragments are not supported (no 68K emulator)");
	patched("a fragment with no main symbol is refused", 256, "\xFF\xFF\xFF\xFF", 4, CFM_ERR_NO_MAIN, 0,
		"the fragment has no main symbol");
	patched("a bad tag is a libpef failure", 0, "X", 1, CFM_ERR_PEF, 0, "tag1 is not 'Joy!'");
	patched("alignment 13 is refused", 94, "\x0D", 1, CFM_ERR_ALIGNMENT, 1,
		"section 1 asks for 2^13 alignment, more than a page");
	patched("totalSize 0xFFFFFFFF is refused", 76, "\xFF\xFF\xFF\xFF", 4, CFM_ERR_TOO_BIG, 1,
		"section 1 needs 4294967296 bytes of pages, which cannot fit the 32-bit guest");
}

static void test_host_failures(void)
{
	struct run r;
	char msg[200];

	go(&r, "hello");
	fake_release(&r.f);
	fake_init(&r.f); r.f.fail_map_at = 1; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a failing map is CFM_ERR_MAP for section 1", r.st == CFM_ERR_MAP && r.e.section == 1);
	CHECK("nothing was resolved or protected, the fragment is untouched", r.f.lookup_calls == 0
		&& r.f.protect_calls == 0 && r.fr.entries.main.address == 0xDEADBEEFu);
	fake_release(&r.f);

	fake_init(&r.f); r.f.fail_protect_at = 0; r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, r.len, &r.h, &r.fr, &r.e);
	CHECK("a failing protect is CFM_ERR_PROTECT for section 0", r.st == CFM_ERR_PROTECT && r.e.section == 0);
	CHECK("and leaves the fragment untouched", r.fr.entries.main.address == 0xDEADBEEFu);
	fake_release(&r.f);

	fake_init(&r.f); r.h = host_of(&r.f); frag_junk(&r.fr);
	r.st = cfm_prepare(r.file, 10, &r.h, &r.fr, &r.e);
	CHECK("a 10-byte file is a libpef failure with its text", r.st == CFM_ERR_PEF && r.e.pef == PEF_ERR_TOO_SHORT
		&& (cfm_error_message(&r.e, msg, sizeof msg), strcmp(msg, pef_status_string(PEF_ERR_TOO_SHORT)) == 0));
	CHECK("and maps nothing", r.f.map_calls == 0);
}

int main(void)
{
	test_code_ranges();
	test_hello();
	test_lifecycle("lifecycle");
	test_lifecycle("init-fails");
	test_import_failures();
	test_library_groups();
	test_host_failures();
	test_refusals();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
