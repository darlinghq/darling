/* SPDX-License-Identifier: GPL-3.0-only */
/* GetMemFragment and CloseConnection of LaunchCFMApp's core (cfm_fragments.c): a container in memory is prepared, its initialization routine
   is called with a fragment initialization block, a second request for the same name shares the connection, and the last CloseConnection
   calls the termination routine and removes the connection. Against a fake host that backs every region with real memory. */
#define _POSIX_C_SOURCE 200809L
#include "cfm_fragments.h"
#include "cfm_initblock.h"
#include "cfm_test.h"

#ifdef __APPLE__
#include <dlfcn.h>
#endif
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "fixture.h"
#include "fixture_m68k.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define CARBONCORE \
	"/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"
#define REGION_AT 0x10000000u
#define TVECT_AT 0x30000000u
#define WRITE_AT 0x5000u
#define CAP FX_MAX
#define FAKE_MAPS 32

struct fake {
	uint32_t next;
	unsigned map_calls, protect_calls, open_calls, lookup_calls, tvect_calls;
	const char *write_in;  /* the image that has write (libSystem by default) */
	const char *also_write_in;  /* a second image that has a write of its own, at WRITE_AT + 4 */
	const char *fail_open;  /* the one image that cannot be opened */
	int fail_map_at, fail_protect_at, fail_tvect;  /* call index (0-based) that fails, -1 for none */
	uint8_t *mem[FAKE_MAPS];
	uint32_t map_len[FAKE_MAPS], map_addr[FAKE_MAPS];
	uint8_t *prot_host[FAKE_MAPS];
	uint32_t prot_len[FAKE_MAPS];
	unsigned prot_val[FAKE_MAPS];
	const char *lookup_path, *lookup_name;
	uint8_t tvect[FAKE_MAPS][8];
	unsigned call_count;
	uint32_t call_tvect[4], call_arg[4];
	uint32_t init_returns;
	uint32_t init_at;
	/* the hooks and the init and term calls, in order: L loaded, I init, T term, R released */
	char order[16];
	unsigned loaded_calls, released_calls;
	int loaded_result;
	const struct cfm_fragment *loaded_frag, *released_frag;
	struct cfm_fragments *table;
	size_t count_at_released;
	int lock_free_at_released;
	const uint8_t *nest_file;   /* when set, the next term call loads this container first, so that an init runs inside the term */
	uint32_t nest_len;
	int busy_after_nested;
	unsigned busy_calls;   /* the init and term calls that ran with cfm_fragments_busy set */
	unsigned own_init_calls;   /* and those that ran with cfm_fragments_own_init set */
	void (*on_init)(struct fake *f);   /* when set, what the next initialization routine does before it returns */
};

static const uint8_t zeros[8192];  /* stands in for a region that was never mapped, so a check can fail, not crash */

static void fake_init(struct fake *f)
{
	unsigned i;

	memset(f, 0, sizeof *f);
	f->next = REGION_AT;
	f->write_in = LIBSYSTEM;
	f->fail_map_at = f->fail_protect_at = -1;
	for (i = 0; i < FAKE_MAPS; i++)
		f->mem[i] = (uint8_t *)zeros;
}

static void fake_release(struct fake *f)
{
	unsigned i;

	for (i = 0; i < f->map_calls && i < FAKE_MAPS; i++)
		if (f->mem[i] != zeros)
			free(f->mem[i]);
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->map_calls++;

	if ((int)n == f->fail_map_at || n >= FAKE_MAPS)
		return 0;
	*host = f->mem[n] = calloc(length, 1);
	*address = f->next;
	f->map_len[n] = length; f->map_addr[n] = f->next;
	f->next += length + CFM_PAGE_SIZE;
	return *host != NULL;
}

/* the regions given back: each must be one that is mapped, whole */
static unsigned unmap_calls, unmap_wrong;

static void fake_unmap(void *ctx, uint8_t *host, uint32_t length)
{
	struct fake *f = ctx;
	unsigned i;

	unmap_calls++;
	for (i = 0; i < FAKE_MAPS; i++)
		if (f->mem[i] == host && f->map_len[i] == length) {
			f->map_len[i] = 0;
			return;
		}
	unmap_wrong++;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;
	unsigned n = f->protect_calls++;

	if ((int)n == f->fail_protect_at)
		return 0;
	if (n < FAKE_MAPS) {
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

	if (f->fail_tvect || n >= FAKE_MAPS)
		return 0;
	*host = f->tvect[n];
	*address = TVECT_AT + 8 * n;
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

static void note(struct fake *f, char what)
{
	size_t n = strlen(f->order);

	if (n < sizeof f->order - 1)
		f->order[n] = what;
}

/* records each call of a fragment routine; the initialization routine (the one called with a nonzero argument) returns init_returns */
static uint32_t fake_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	struct fake *f = ctx;

	note(f, arg != 0 ? 'I' : 'T');
	if (f->table != NULL && cfm_fragments_busy(f->table))
		f->busy_calls++;
	if (f->table != NULL && cfm_fragments_own_init(f->table))
		f->own_init_calls++;
	if (f->call_count < 4) {
		f->call_tvect[f->call_count] = tvect;
		f->call_arg[f->call_count] = arg;
	}
	f->call_count++;
	if (arg == 0 && f->nest_file != NULL) {
		const uint8_t *file = f->nest_file;
		struct cfm_connection *inner = NULL;
		uint32_t at;

		f->nest_file = NULL;
		cfm_get_mem_fragment(f->table, file, f->nest_len, "Inner", CFM_LOAD_REFERENCE, &inner, &at);
		f->busy_after_nested = cfm_fragments_busy(f->table);
	}
	if (arg != 0 && f->on_init != NULL) {
		void (*on_init)(struct fake *) = f->on_init;

		f->on_init = NULL;
		on_init(f);
	}
	return arg != 0 ? f->init_returns : 0;
}

static int fake_loaded(void *ctx, const struct cfm_fragment *frag)
{
	struct fake *f = ctx;

	f->loaded_calls++;
	f->loaded_frag = frag;
	note(f, 'L');
	return f->loaded_result;
}

static void fake_released(void *ctx, const struct cfm_fragment *frag)
{
	struct fake *f = ctx;

	f->released_calls++;
	f->released_frag = frag;
	f->count_at_released = f->table->count;
	if ((f->lock_free_at_released = pthread_mutex_trylock(&f->table->lock) == 0))
		pthread_mutex_unlock(&f->table->lock);
	note(f, 'R');
}

static void hook(struct cfm_fragments *fr, struct fake *fk)
{
	fk->table = fr;
	fk->loaded_result = 1;
	fr->hook_ctx = fk;
	fr->loaded = fake_loaded;
	fr->released = fake_released;
}

static int no_library(void *ctx, const char *name)
{
	(void)ctx; (void)name;
	return 0;
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f; h.map = fake_map; h.protect = fake_protect; h.open_library = fake_open;
	h.lookup = fake_lookup; h.alloc_tvect = fake_tvect; h.flush = fake_flush; h.call = fake_call;
	return h;
}


static void test_lifecycle(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL, *c2 = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0, main2 = 0, found = 0;
	uint8_t cls = 0;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	CHECK("the table starts", cfm_fragments_init(&fr, &h));
	CHECK("a bad option is paramErr", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", 3, &c, &main_at) == CFM_FRAG_PARAM);
	CHECK("a find of a name that was never made is not found", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_FIND, &c, &main_at)
		== CFM_FRAG_NO_LIBRARY);
	{
		struct cfm_fragment program;
		struct cfm_error program_error;
		struct cfm_connection *own = NULL, *other = NULL;
		size_t before = fr.count;

		CHECK("the program is prepared", cfm_prepare_library(file, len, &h, &program, &program_error) == CFM_OK
			&& cfm_fragments_add_program(&fr, &program, file, (uint32_t)len));
		CHECK("kFindCFrag with no name finds the program by its container", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "",
			CFM_LOAD_FIND, &own, &main_at) == CFM_FRAG_OK && own != NULL && main_at == program.entries.main.address
			&& fr.count == before + 1);
		CHECK("but not from other bytes", cfm_get_mem_fragment(&fr, file, (uint32_t)len - 1, "", CFM_LOAD_FIND, &other,
			&main_at) == CFM_FRAG_NO_LIBRARY && other == NULL);
		CHECK("closing it ends nothing", cfm_close_connection(&fr, own) == CFM_FRAG_OK && fr.count == before + 1);
		cfm_fragments_release_all(&fr);
		CHECK("and the process's end leaves it", fr.count == before + 1);
		cfm_fragments_destroy(&fr);
		cfm_fragment_free(&program);
		CHECK("the table starts again", cfm_fragments_init(&fr, &h));
	}
	CHECK("a container is prepared", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_OK
		&& c != NULL && fr.count == 1);
	CHECK("main is the vector of the fragment's main", main_at != 0 && fk.call_count == 1);
	CHECK("the initialization routine ran with a block", fk.call_tvect[0] != 0 && fk.call_arg[0] != 0);
	CHECK("a second request of the name shares the connection and does not initialize again",
		cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c2, &main2) == CFM_FRAG_OK && c2 == c && main2 == main_at
		&& fk.call_count == 1 && fr.count == 1);
	CHECK("a symbol the fragment does not export is not found", cfm_find_symbol(&fr, c, "nothing", &found, &cls) == CFM_FRAG_NO_SYMBOL);
	CHECK("the first close keeps the connection and calls no term", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fr.count == 1
		&& fk.call_count == 1);
	CHECK("the last close removes it and calls the termination routine", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fr.count == 0
		&& fk.call_count == 2 && fk.call_arg[1] == 0);
	CHECK("a connection that is gone is not found", cfm_close_connection(&fr, c) == CFM_FRAG_CONNECTION);
	CHECK("FindSymbol on it is the same", cfm_find_symbol(&fr, c, "nothing", &found, &cls) == CFM_FRAG_CONNECTION);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

/* the references a fragment's connection holds: kReferenceCFrag and a private copy make one, kFindCFrag none (RT pp. 1-12, 1-13; GUESS G1) */
/* The initialization block of the fragment made last, in the fake's memory (the third region of its load) */
static const uint8_t *block_of(const struct fake *f, uint32_t address)
{
	unsigned i;

	for (i = 0; i < FAKE_MAPS; i++)
		if (f->mem[i] != zeros && address >= f->map_addr[i] && address - f->map_addr[i] < f->map_len[i])
			return f->mem[i] + (address - f->map_addr[i]);
	return zeros;
}

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* The last close of a connection gives the memory of its sections back, and only that */
static void test_sections_released(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0;
	unsigned i, sections = 0;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	h.unmap = fake_unmap;
	unmap_calls = unmap_wrong = 0;
	CHECK("unmap: the table starts", cfm_fragments_init(&fr, &h));
	CHECK("unmap: a container is prepared, twice", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at)
		== CFM_FRAG_OK && cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_OK);
	for (i = 0; c != NULL && i < c->fragment->section_count; i++)
		sections += c->fragment->section_address[i] != 0;
	CHECK("unmap: the first close keeps the sections", cfm_close_connection(&fr, c) == CFM_FRAG_OK && unmap_calls == 0);
	CHECK("unmap: the last close gives each of them back once", cfm_close_connection(&fr, c) == CFM_FRAG_OK && sections != 0
		&& unmap_calls == sections && unmap_wrong == 0);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

static void test_disk_fragment(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL;
	uint8_t file[CAP], spec[CFM_FSSPEC_SIZE];
	const uint8_t *block;
	uint32_t main_at = 0, i;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	for (i = 0; i < sizeof spec; i++)
		spec[i] = (uint8_t)(i + 1);
	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	CHECK("a fragment of a file is made", cfm_get_disk_fragment(&fr, file, (uint32_t)len, spec, 4096, "Lib", CFM_LOAD_REFERENCE, &c,
		&main_at) == CFM_FRAG_OK && fk.call_count == 1);
	block = block_of(&fk, fk.call_arg[0]);
	CHECK("its initialization routine gets the disk locator with a copy of the file specification", be32(block + 12) == 1
		&& be32(block + 16) == fk.call_arg[0] + CFM_INIT_BLOCK_AREA && be32(block + 20) == 4096 && be32(block + 24) == len
		&& memcmp(block_of(&fk, be32(block + 16)), spec, sizeof spec) == 0);
}

static void test_counts(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL, *got = NULL, *copy = NULL, *later = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	CHECK("a fragment is made", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_OK);
	CHECK("GetSharedLibrary by its name is a second reference to it", cfm_get_shared_library(&fr, "Lib", CFM_ARCH_POWERPC,
		CFM_LOAD_REFERENCE, &got) == CFM_FRAG_OK && got == c && c->uses == 2);
	CHECK("the first close keeps it", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fr.count == 1 && fk.call_count == 1);
	CHECK("the second frees it and runs the termination routine", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fr.count == 0
		&& fk.call_count == 2);

	CHECK("a fragment is made again", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_OK);
	CHECK("kFindCFrag of GetSharedLibrary takes no use", cfm_get_shared_library(&fr, "Lib", CFM_ARCH_POWERPC, CFM_LOAD_FIND, &got)
		== CFM_FRAG_OK && got == c && c->uses == 1);
	CHECK("kFindCFrag of GetMemFragment takes none either", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_FIND, &got,
		&main_at) == CFM_FRAG_OK && got == c && c->uses == 1);
	CHECK("so one close frees it", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fr.count == 0);

	CHECK("a private copy is a fragment of its own", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_PRIVATE, &copy,
		&main_at) == CFM_FRAG_OK && copy->uses == 1 && fk.call_count == 5);
	CHECK("a later reference of the name does not find it: it is a second connection", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib",
		CFM_LOAD_REFERENCE, &later, &main_at) == CFM_FRAG_OK && later != copy && fr.count == 2 && fk.call_count == 6);
	CHECK("nor does kFindCFrag of either entry point find the copy first", cfm_get_shared_library(&fr, "Lib", CFM_ARCH_POWERPC,
		CFM_LOAD_FIND, &got) == CFM_FRAG_OK && got == later && cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_FIND, &got,
		&main_at) == CFM_FRAG_OK && got == later);
	CHECK("closing the copy leaves the other", cfm_close_connection(&fr, copy) == CFM_FRAG_OK && fr.count == 1 && later->uses == 1);
	CHECK("the last close frees the table", cfm_close_connection(&fr, later) == CFM_FRAG_OK && fr.count == 0);
	CHECK("the format error is fragFragmentFormatErr", CFM_FRAG_FORMAT == -2806);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

/* a process that quits releases its connections oldest first, each with its term, whatever its uses (RT 1-36) */
static void test_release_all(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *a = NULL, *a2 = NULL, *b = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0, term_a, term_b;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	fk.loaded_result = 1;
	CHECK("two fragments are made, the first used twice", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "First", CFM_LOAD_REFERENCE, &a, &main_at)
		== CFM_FRAG_OK && cfm_get_mem_fragment(&fr, file, (uint32_t)len, "First", CFM_LOAD_REFERENCE, &a2, &main_at) == CFM_FRAG_OK
		&& cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Second", CFM_LOAD_REFERENCE, &b, &main_at) == CFM_FRAG_OK && a == a2 && a != b);
	term_a = a->term;
	term_b = b->term;
	CHECK("their terms are different vectors", term_a != 0 && term_b != 0 && term_a != term_b);
	memset(fk.order, 0, sizeof fk.order);
	fk.call_count = 0;
	fk.released_calls = 0;
	cfm_fragments_release_all(&fr);
	CHECK("the first one's term runs first, then the second's, each followed by its released", strcmp(fk.order, "TRTR") == 0 && fk.call_count == 2
		&& fk.call_tvect[0] == term_a && fk.call_tvect[1] == term_b && fk.call_arg[0] == 0 && fk.call_arg[1] == 0);
	CHECK("the table is empty although the first had two uses", fr.count == 0 && fk.released_calls == 2);
	cfm_fragments_release_all(&fr);
	CHECK("releasing again does nothing", fk.call_count == 2 && fk.released_calls == 2);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

/* The test stands in for pthread_mutex_unlock, so that it can let a second thread run where the table's lock is let go: the one place where
   another thread can get in between two steps of a call. No routine of a fragment runs there, so a hook of the fake host cannot. ELF linkers
   do it with -Wl,--wrap. Mach-O's has no such option, but there the calls of cfm_fragments.c, which is linked into this same image, go to
   the image's own definition, and the system's is the next one. */
#ifdef __APPLE__
#define UNLOCK pthread_mutex_unlock
static int real_unlock(pthread_mutex_t *mutex)
{
	static int (*_Atomic next)(pthread_mutex_t *);
	int (*fn)(pthread_mutex_t *) = next;

	if (fn == NULL) {
		*(void **)&fn = dlsym(RTLD_NEXT, "pthread_mutex_unlock");
		if (fn == NULL)
			abort();
		next = fn;
	}
	return fn(mutex);
}
#else
#define UNLOCK __wrap_pthread_mutex_unlock
int __real_pthread_mutex_unlock(pthread_mutex_t *mutex);
int __wrap_pthread_mutex_unlock(pthread_mutex_t *mutex);
#define real_unlock __real_pthread_mutex_unlock
#endif

static struct {
	pthread_mutex_t *lock;   /* when set, the next time `thread` lets this lock go a second thread closes `target` and is joined */
	pthread_t thread;
	struct cfm_fragments *table;
	struct cfm_connection *target;
	int ran;
	int16_t result;
	unsigned calls_after;    /* the fragment routines that had run when the second thread's close had returned */
} gap;

static void *closes_in_gap(void *arg)
{
	struct fake *f = arg;

	gap.result = cfm_close_connection(gap.table, gap.target);
	gap.calls_after = f->call_count;
	return NULL;
}

int UNLOCK(pthread_mutex_t *mutex)
{
	int result = real_unlock(mutex);

	if (gap.lock == mutex && pthread_equal(gap.thread, pthread_self())) {
		pthread_t closer;

		gap.lock = NULL;
		gap.ran = pthread_create(&closer, NULL, closes_in_gap, gap.table->hook_ctx) == 0 && pthread_join(closer, NULL) == 0;
	}
	return result;
}

/* A second thread closes a connection at the moment the release of all has chosen it and let the lock go: the connection is the release's
   alone by then (GUESS G10). Before, the release looked it up again by its address after the lock, so the other thread's close ended it
   first, and a connection made at that address in between would have been released out of turn. */
static void test_release_all_owns(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *a = NULL, *a2 = NULL, *b = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0, term_a, term_b;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	CHECK("two fragments are made, the first used twice", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "First", CFM_LOAD_REFERENCE, &a, &main_at)
		== CFM_FRAG_OK && cfm_get_mem_fragment(&fr, file, (uint32_t)len, "First", CFM_LOAD_REFERENCE, &a2, &main_at) == CFM_FRAG_OK
		&& cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Second", CFM_LOAD_REFERENCE, &b, &main_at) == CFM_FRAG_OK && a == a2 && a != b);
	term_a = a->term;
	term_b = b->term;
	memset(fk.order, 0, sizeof fk.order);
	fk.call_count = 0;
	fk.released_calls = 0;
	memset(&gap, 0, sizeof gap);
	gap.table = &fr;
	gap.target = a;
	gap.result = -1;
	gap.thread = pthread_self();
	gap.lock = &fr.lock;
	cfm_fragments_release_all(&fr);
	CHECK("a second thread closed the first connection where the release of all let the lock go", gap.ran && gap.lock == NULL);
	CHECK("it found no such connection, took no use and ran no term", gap.result == CFM_FRAG_CONNECTION && gap.calls_after == 0);
	CHECK("the release ran each term once, the first one's first, each followed by its released", strcmp(fk.order, "TRTR") == 0
		&& fk.call_count == 2 && fk.call_tvect[0] == term_a && fk.call_tvect[1] == term_b && fr.count == 0 && fk.released_calls == 2);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

/* The same moment in a close: the connection whose last use has ended is out of the table when the lock is let go, so that a second
   thread's close of it finds none and does not end it again. */
static void test_close_owns(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *a = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	CHECK("a fragment with one use is made", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "First", CFM_LOAD_REFERENCE, &a, &main_at)
		== CFM_FRAG_OK);
	memset(fk.order, 0, sizeof fk.order);
	fk.call_count = 0;
	fk.released_calls = 0;
	memset(&gap, 0, sizeof gap);
	gap.table = &fr;
	gap.target = a;
	gap.thread = pthread_self();
	gap.lock = &fr.lock;
	CHECK("its close ends it", cfm_close_connection(&fr, a) == CFM_FRAG_OK && strcmp(fk.order, "TR") == 0 && fr.count == 0);
	CHECK("a second thread's close, where the first let the lock go, found no such connection and ran no term", gap.ran && gap.lock == NULL
		&& gap.result == CFM_FRAG_CONNECTION && gap.calls_after == 0 && fk.call_count == 1 && fk.released_calls == 1);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

/* the hooks of a front end that keeps state per fragment: loaded before init, released after term, once per fragment */
static void test_hooks(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL, *c2 = NULL;
	uint8_t file[CAP];
	uint32_t main_at = 0;
	size_t len = fixture_build("lifecycle", file, sizeof file);

	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	fk.loaded_result = 0;
	CHECK("a load the hook refuses fails with fragNoMem and calls no init", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib",
		CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_NO_MEMORY && c == NULL && fr.count == 0 && strcmp(fk.order, "L") == 0
		&& fk.call_count == 0 && fk.loaded_frag != NULL);
	CHECK("and released is not called for it", fk.released_calls == 0);
	fk.loaded_result = 1;
	fk.order[0] = 0;
	CHECK("loaded runs before init", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_OK
		&& strcmp(fk.order, "LI") == 0 && fk.loaded_calls == 2);
	CHECK("a second reference calls neither hook", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c2, &main_at)
		== CFM_FRAG_OK && fk.loaded_calls == 2 && fk.released_calls == 0);
	CHECK("the first close does not release", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fk.released_calls == 0
		&& strcmp(fk.order, "LI") == 0);
	CHECK("the last close runs term, then released, with the connection out of the table", cfm_close_connection(&fr, c) == CFM_FRAG_OK
		&& strcmp(fk.order, "LITR") == 0 && fk.released_calls == 1 && fk.released_frag == fk.loaded_frag && fk.count_at_released == 0 && fk.lock_free_at_released);
	CHECK("init and term both ran with the table busy, and it is not busy after", fk.busy_calls == 2 && !cfm_fragments_busy(&fr));
	CHECK("only init ran as an init of its own thread, and none runs after", fk.own_init_calls == 1 && !cfm_fragments_own_init(&fr));
	/* a term routine that runs while another fragment's init starts and ends: the table stays busy until the outer routine leaves */
	fk.order[0] = 0;
	fk.call_count = 0;
	CHECK("a second fragment is loaded", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Outer", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_OK);
	fk.nest_file = file;
	fk.nest_len = (uint32_t)len;
	fk.busy_after_nested = -1;
	CHECK("its term loads another, whose init and end leave the table busy", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fk.busy_after_nested == 1);
	CHECK("and it is not busy after the outer term", !cfm_fragments_busy(&fr));
	CHECK("the init that ran inside the term was not an init on its own: a term routine was running", fk.own_init_calls == 2);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	len = fixture_build("init-fails", file, sizeof file);
	fake_init(&fk);
	fk.init_returns = 1;
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	fk.count_at_released = 99;
	CHECK("an init that fails after loaded calls released once, and no term", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Bad",
		CFM_LOAD_REFERENCE, &c, &main_at) == 1 && fr.count == 0 && strcmp(fk.order, "LIR") == 0 && fk.released_calls == 1
		&& fk.released_frag == fk.loaded_frag);
	CHECK("released then sees the connection out of the table and the lock free", fk.count_at_released == 0 && fk.lock_free_at_released);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

static uint32_t read_guest32(const struct fake *f, uint32_t address)
{
	unsigned i;

	for (i = 0; i < f->map_calls && i < FAKE_MAPS; i++)
		if (address >= f->map_addr[i] && address + 4 <= f->map_addr[i] + f->map_len[i]) {
			const uint8_t *p = f->mem[i] + (address - f->map_addr[i]);

			return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
		}
	return 0;
}

/* CountSymbols, GetIndSymbol and the class FindSymbol reports, on the byte-built CFM-68K library of fixture_m68k.h */
static void test_symbols(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL, *table_lib = NULL;
	uint8_t file[FX68_MAX];
	char name[CFM_EXPORT_NAME_MAX], seen[FX68_COUNT + 1][CFM_EXPORT_NAME_MAX];
	uint32_t main_at = 0, count = 0, address, found_address;
	uint8_t cls, found_cls;
	unsigned i, j, data = 0, vectors = 0, agree = 1, distinct = 1;
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);

	fake_init(&fk);
	h = host_of(&fk);
	h.runs_m68k = 1;
	cfm_fragments_init(&fr, &h);
	CHECK("a CFM-68K library is made", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "FixLib", CFM_LOAD_REFERENCE, &c, &main_at)
		== CFM_FRAG_OK);
	CHECK("CountSymbols counts the vectors and the data export", cfm_count_symbols(&fr, c, &count) == CFM_FRAG_OK
		&& count == FX68_COUNT + 1);
	for (i = 0; i < count && i < FX68_COUNT + 1; i++) {
		address = found_address = 0; cls = found_cls = 0xEE;
		agree = agree && cfm_get_ind_symbol(&fr, c, i, name, &address, &cls) == CFM_FRAG_OK
			&& cfm_find_symbol(&fr, c, name, &found_address, &found_cls) == CFM_FRAG_OK && address == found_address
			&& cls == found_cls && address != 0;
		data += cls == PEF_SYMBOL_DATA;
		vectors += cls == CFM_SYMBOL_TVECT;
		strcpy(seen[i], name);
		for (j = 0; j < i; j++)
			distinct = distinct && strcmp(seen[j], name) != 0;
	}
	CHECK("every index 0 to count - 1 names a symbol that FindSymbol finds at the same address and class", agree && distinct);
	CHECK("one is data and the rest are vectors", data == 1 && vectors == FX68_COUNT);
	CHECK("magic_data is class 1, at the data the fixture stores its magic in", cfm_find_symbol(&fr, c, "magic_data", &address, &cls)
		== CFM_FRAG_OK && cls == PEF_SYMBOL_DATA && read_guest32(&fk, address) == FX68_MAGIC);
	CHECK("sub3 is a vector", cfm_find_symbol(&fr, c, "sub3", &address, &cls) == CFM_FRAG_OK && cls == CFM_SYMBOL_TVECT);
	{
		/* the data export again with the class of a direct data area symbol (3, kTOCCFragSymbol) and of glue (4), then 5, which PEF does not define
		   (GUESS G11): the export is the last one of the table, its class the top byte of its first long */
		struct pef_container pc;
		struct pef_loader pl;
		struct cfm_connection *toc = NULL;
		uint8_t *entry = NULL;
		uint8_t klass;

		if (pef_open(file, len, &pc) == PEF_OK && pef_loader_open(&pc, &pl) == PEF_OK)
			entry = (uint8_t *)pl.buf + pl.export_hash_offset + 4u * (1u << pl.export_hash_power) + 4u * pl.exported_symbol_count
				+ 10u * (pl.exported_symbol_count - 1);
		CHECK("the data export of the fixture is found in its loader section", entry != NULL && (entry[0] & 0x0F) == PEF_SYMBOL_DATA);
		for (klass = PEF_SYMBOL_TOC; entry != NULL && klass <= PEF_SYMBOL_GLUE + 1; klass++) {
			char lib[16];

			entry[0] = klass;
			snprintf(lib, sizeof lib, "ClassLib%u", klass);
			address = 0; cls = 0xEE;
			if (cfm_get_mem_fragment(&fr, file, (uint32_t)len, lib, CFM_LOAD_REFERENCE, &toc, &main_at) != CFM_FRAG_OK) {
				CHECK("a library with the export of another class is made", 0);
				break;
			}
			if (klass <= PEF_SYMBOL_GLUE)
				CHECK("a TOC or glue export is found with its class, at its address in its section", cfm_find_symbol(&fr, toc, "magic_data", &address, &cls)
					== CFM_FRAG_OK && cls == klass && read_guest32(&fk, address) == FX68_MAGIC);
			else
				CHECK("an export of class 5, which PEF does not define, is not found", cfm_find_symbol(&fr, toc, "magic_data", &address, &cls)
					== CFM_FRAG_NO_SYMBOL && cls == 0xEE);
			cfm_close_connection(&fr, toc);
		}
		if (entry != NULL)
			entry[0] = PEF_SYMBOL_DATA;
	}
	address = 0xDEADBEEFu; cls = 0xEE; strcpy(name, "untouched");
	CHECK("the index count is past the end, and the outputs stay", cfm_get_ind_symbol(&fr, c, count, name, &address, &cls)
		== CFM_FRAG_NO_SYMBOL && address == 0xDEADBEEFu && cls == 0xEE && strcmp(name, "untouched") == 0);
	CHECK("a connection that is not in the table", cfm_count_symbols(&fr, NULL, &count) == CFM_FRAG_CONNECTION
		&& cfm_get_ind_symbol(&fr, NULL, 0, name, &address, &cls) == CFM_FRAG_CONNECTION);
	CHECK("a library of the table has no list", cfm_get_shared_library(&fr, "StdCLib", CFM_ARCH_M68K, CFM_LOAD_REFERENCE, &table_lib)
		== CFM_FRAG_OK && cfm_count_symbols(&fr, table_lib, &count) == CFM_FRAG_PARAM
		&& cfm_get_ind_symbol(&fr, table_lib, 0, name, &address, &cls) == CFM_FRAG_PARAM);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

static void test_failures(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL;
	uint8_t file[CAP], junk[64];
	uint32_t main_at = 0;
	size_t len = fixture_build("init-fails", file, sizeof file);

	fake_init(&fk);
	fk.init_returns = 1;
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	CHECK("an initialization routine's error is the result", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Bad", CFM_LOAD_REFERENCE, &c,
		&main_at) == 1 && c == NULL && fr.count == 0);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	fake_init(&fk);
	h = host_of(&fk);
	cfm_fragments_init(&fr, &h);
	memset(junk, 0x41, sizeof junk);
	len = fixture_build("missing-lib", file, sizeof file);
	CHECK("an import of a library that is not there is cfragNoLibraryErr", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c,
		&main_at) == CFM_FRAG_NO_LIBRARY && fr.count == 0);
	CHECK("the sentence for the refusal names the missing library", strstr(fr.last_error, "NoSuchLib") != NULL);
	CHECK("bytes that are not a container are the format error", cfm_get_mem_fragment(&fr, junk, sizeof junk, "Junk", CFM_LOAD_REFERENCE, &c,
		&main_at) == CFM_FRAG_FORMAT && fr.count == 0);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	fake_init(&fk);
	h = host_of(&fk);
	h.has_library = no_library;
	cfm_fragments_init(&fr, &h);
	len = fixture_build("hello", file, sizeof file);
	CHECK("an import of a library the host has nothing of (cfm_host.h has_library) is cfragNoLibraryErr too", cfm_get_mem_fragment(&fr, file,
		(uint32_t)len, "Lib", CFM_LOAD_REFERENCE, &c, &main_at) == CFM_FRAG_NO_LIBRARY && fr.count == 0);
	CHECK("the sentence says that the library is absent", strstr(fr.last_error, "\"StdCLib\" is absent") != NULL);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

/* what an initialization routine that calls the API saw, and what a second thread did meanwhile */
static struct {
	const uint8_t *file;
	uint32_t len;
	struct cfm_connection *other;   /* a fragment loaded before */
	int found_self, found_own_symbol, found_other_symbol, last_use_kept, shared, gave_back, table_library, nested, released_others;
	int own_init, other_thread_own_init;
	pthread_t thread;
	int thread_started;
	int thread_call;                /* which call the second thread makes: one of the THREAD_ values */
	struct cfm_connection *self;
	atomic_int thread_done;
	int done_during_init;
	int16_t thread_result;
	struct cfm_connection *thread_connection;
} re;

static void *asks_own_init(void *arg)
{
	re.other_thread_own_init = cfm_fragments_own_init(arg);
	return NULL;
}

static void init_calls_api(struct fake *f)
{
	struct cfm_connection *self = NULL, *again = NULL, *lib = NULL, *inner = NULL;
	uint32_t at = 0;
	uint8_t cls = 0;
	size_t count;
	pthread_t other;

	re.own_init = cfm_fragments_own_init(f->table);
	re.other_thread_own_init = -1;
	if (pthread_create(&other, NULL, asks_own_init, f->table) == 0)
		pthread_join(other, NULL);
	re.found_self = cfm_get_shared_library(f->table, "Self", CFM_ARCH_M68K, CFM_LOAD_FIND, &self) == CFM_FRAG_OK && self != NULL;
	if (!re.found_self)
		return;
	re.found_own_symbol = cfm_find_symbol(f->table, self, "sub3", &at, &cls) == CFM_FRAG_OK && at != 0 && cls == CFM_SYMBOL_TVECT;
	re.found_other_symbol = cfm_find_symbol(f->table, re.other, "sub3", &at, &cls) == CFM_FRAG_OK;
	count = f->table->count;
	re.last_use_kept = cfm_close_connection(f->table, self) == CFM_FRAG_CONNECTION && f->table->count == count && self->uses == 1;
	re.shared = cfm_get_mem_fragment(f->table, re.file, re.len, "Self", CFM_LOAD_REFERENCE, &again, &at) == CFM_FRAG_OK && again == self
		&& self->uses == 2 && f->call_count == 1;
	re.gave_back = cfm_close_connection(f->table, self) == CFM_FRAG_OK && self->uses == 1;
	re.table_library = cfm_get_shared_library(f->table, "StdCLib", CFM_ARCH_M68K, CFM_LOAD_REFERENCE, &lib) == CFM_FRAG_OK;
	re.nested = cfm_get_mem_fragment(f->table, re.file, re.len, "Nested", CFM_LOAD_REFERENCE, &inner, &at) == CFM_FRAG_OK && inner != self
		&& f->call_count == 2 && cfm_fragments_busy(f->table);
	cfm_fragments_release_all(f->table);
	re.released_others = f->table->count == 2 && f->table->connections[0] == self;
}

/* takes a use of itself and loads another fragment, whose init succeeds, then fails */
static void init_loads_then_fails(struct fake *f)
{
	struct cfm_connection *self = NULL, *inner = NULL;
	uint32_t at = 0;

	f->init_returns = 0;
	re.shared = cfm_get_shared_library(f->table, "Self", CFM_ARCH_M68K, CFM_LOAD_REFERENCE, &self) == CFM_FRAG_OK && self->uses == 2;
	re.nested = cfm_get_mem_fragment(f->table, re.file, re.len, "Nested", CFM_LOAD_REFERENCE, &inner, &at) == CFM_FRAG_OK;
	f->init_returns = 1;
}

enum { THREAD_LOADS, THREAD_FINDS, THREAD_RELEASES_ALL, THREAD_FINDS_SYMBOL, THREAD_CLOSES, THREAD_COUNTS, THREAD_INDEXES, THREAD_CALLS };

static void *second_thread(void *arg)
{
	struct cfm_fragments *fr = arg;
	uint32_t at = 0;

	char name[CFM_EXPORT_NAME_MAX];
	uint32_t count = 0;
	uint8_t cls = 0;

	re.thread_result = CFM_FRAG_OK;
	switch (re.thread_call) {
	case THREAD_LOADS: re.thread_result = cfm_get_mem_fragment(fr, re.file, re.len, "Self", CFM_LOAD_REFERENCE, &re.thread_connection, &at); break;
	case THREAD_FINDS: re.thread_result = cfm_get_shared_library(fr, "Self", CFM_ARCH_M68K, CFM_LOAD_FIND, &re.thread_connection); break;
	case THREAD_RELEASES_ALL: cfm_fragments_release_all(fr); break;
	case THREAD_FINDS_SYMBOL: re.thread_result = cfm_find_symbol(fr, re.self, "sub3", &at, &cls); break;
	case THREAD_CLOSES: re.thread_result = cfm_close_connection(fr, re.self); break;
	case THREAD_COUNTS: re.thread_result = cfm_count_symbols(fr, re.self, &count); break;
	default: re.thread_result = cfm_get_ind_symbol(fr, re.self, 0, name, &at, &cls); break;
	}
	atomic_store(&re.thread_done, 1);
	return NULL;
}

/* a second thread calls while the init runs, and while a fragment that the init loads starts and ends an init of its own: it has time to
   end, and must not */
static void init_while_another_asks(struct fake *f)
{
	const struct timespec wait = { 0, 150 * 1000 * 1000 };
	struct cfm_connection *inner = NULL;
	uint32_t at = 0;

	if (cfm_get_shared_library(f->table, "Self", CFM_ARCH_M68K, CFM_LOAD_FIND, &re.self) != CFM_FRAG_OK
		|| pthread_create(&re.thread, NULL, second_thread, f->table) != 0)
		return;
	re.thread_started = 1;
	nanosleep(&wait, NULL);
	re.nested = cfm_get_mem_fragment(f->table, re.file, re.len, "Nested", CFM_LOAD_REFERENCE, &inner, &at) == CFM_FRAG_OK;
	nanosleep(&wait, NULL);
	re.done_during_init = atomic_load(&re.thread_done);
}

/* a second thread asks for the fragment while its init runs, and the init then fails */
static void init_fails_while_another_asks(struct fake *f)
{
	const struct timespec wait = { 0, 150 * 1000 * 1000 };

	re.thread_started = pthread_create(&re.thread, NULL, second_thread, f->table) == 0;
	nanosleep(&wait, NULL);
	re.done_during_init = atomic_load(&re.thread_done);
}

/* An initialization routine may call the API (RT 1-35: it runs when the fragment's imports are resolved, and FindSymbol and GetSharedLibrary
   are imports like any other): the table's lock is not held across it, its own fragment is found and not initialized again, and a second
   thread's call waits for the routine's end (GUESS G7, G8, G9). Before, the first such call waited for the lock its caller held. */
static void test_init_reentry(void)
{
	struct fake fk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c = NULL, *got = NULL;
	uint8_t file[FX68_MAX], lib[FX68_MAX];
	uint32_t main_at = 0;
	size_t len = fx68_build(file, sizeof file, FX68_APP), lib_len = fx68_build(lib, sizeof lib, FX68_LIBRARY);
	int call;

	fake_init(&fk);
	h = host_of(&fk);
	h.runs_m68k = 1;
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	memset(&re, 0, sizeof re);
	re.file = file;
	re.len = (uint32_t)len;
	CHECK("a library without init is loaded first", cfm_get_mem_fragment(&fr, lib, (uint32_t)lib_len, "FixLib", CFM_LOAD_REFERENCE, &re.other,
		&main_at) == CFM_FRAG_OK && fk.call_count == 0);
	fk.on_init = init_calls_api;
	CHECK("a fragment whose init calls the API is loaded", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Self", CFM_LOAD_REFERENCE, &c, &main_at)
		== CFM_FRAG_OK && c != NULL);
	CHECK("its init found its own connection by name", re.found_self);
	CHECK("the init is its thread's own, and not another thread's (the question does not wait)", re.own_init == 1 && re.other_thread_own_init == 0);
	CHECK("and a symbol of its own, and one of a fragment loaded before", re.found_own_symbol && re.found_other_symbol);
	CHECK("it could not end the load's own use", re.last_use_kept);
	CHECK("a request for its own name shared the connection and ran no second init", re.shared);
	CHECK("a use it took it could give back", re.gave_back);
	CHECK("it connected to a library of the table and loaded another fragment, whose init ran inside it", re.table_library && re.nested);
	CHECK("a release of all from inside it released the other fragments and left its own", re.released_others);
	CHECK("after it the fragment has one use and the table is not busy", fr.count == 2 && c->uses == 1 && !cfm_fragments_busy(&fr)
		&& fk.call_count == 2);
	CHECK("and its last use can be ended now", cfm_close_connection(&fr, c) == CFM_FRAG_OK && fr.count == 1);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	fake_init(&fk);
	h = host_of(&fk);
	h.runs_m68k = 1;
	cfm_fragments_init(&fr, &h);
	hook(&fr, &fk);
	memset(&re, 0, sizeof re);
	re.file = file;
	re.len = (uint32_t)len;
	fk.on_init = init_loads_then_fails;
	fk.init_returns = 1;
	c = NULL;
	CHECK("an init that took a use of itself and loaded another fragment fails with its code", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Self",
		CFM_LOAD_REFERENCE, &c, &main_at) == 1 && c == NULL && re.shared && re.nested);
	CHECK("its fragment is out of the table, released once, and the one it loaded stays", fr.count == 1
		&& strcmp(fr.connections[0]->library, "Nested") == 0 && strcmp(fk.order, "LILIR") == 0 && fk.released_calls == 1
		&& fk.count_at_released == 1 && fk.lock_free_at_released);
	CHECK("and its name is not found", cfm_get_shared_library(&fr, "Self", CFM_ARCH_M68K, CFM_LOAD_FIND, &got) == CFM_FRAG_NO_LIBRARY);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	for (call = 0; call < THREAD_CALLS; call++) {
		const size_t left = call == THREAD_RELEASES_ALL ? 0 : call == THREAD_CLOSES ? 1 : 2;

		fake_init(&fk);
		h = host_of(&fk);
		h.runs_m68k = 1;
		cfm_fragments_init(&fr, &h);
		hook(&fr, &fk);
		memset(&re, 0, sizeof re);
		re.file = file;
		re.len = (uint32_t)len;
		re.thread_call = call;
		re.thread_result = -1;
		fk.on_init = init_while_another_asks;
		c = NULL;
		CHECK("a fragment is loaded while a second thread calls", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Self", CFM_LOAD_REFERENCE,
			&c, &main_at) == CFM_FRAG_OK && re.nested && re.thread_started && pthread_join(re.thread, NULL) == 0);
		CHECK("the second thread waited for the end of the outer init, past the nested one", !re.done_during_init && atomic_load(&re.thread_done));
		CHECK("and then its call was served, with no further init", re.thread_result == CFM_FRAG_OK && fk.call_count == 2 && fr.count == left);
		if (call == THREAD_LOADS || call == THREAD_FINDS)
			CHECK("with the same connection", re.thread_connection == c && c->uses == (call == THREAD_LOADS ? 2u : 1u));
		cfm_fragments_destroy(&fr);
		fake_release(&fk);
	}

	fake_init(&fk);
	h = host_of(&fk);
	h.runs_m68k = 1;
	cfm_fragments_init(&fr, &h);
	memset(&re, 0, sizeof re);
	re.thread_call = THREAD_FINDS;
	fk.table = &fr;
	fk.on_init = init_fails_while_another_asks;
	fk.init_returns = 1;
	CHECK("an init fails while a second thread asks for its fragment", cfm_get_mem_fragment(&fr, file, (uint32_t)len, "Self", CFM_LOAD_REFERENCE,
		&c, &main_at) == 1 && re.thread_started && pthread_join(re.thread, NULL) == 0);
	CHECK("the second thread waited, was woken, and found no such library", !re.done_during_init && atomic_load(&re.thread_done)
		&& re.thread_result == CFM_FRAG_NO_LIBRARY && re.thread_connection == NULL && fr.count == 0);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

struct m68k_fake {
	unsigned call_count, call0_count;
	uint32_t last_tvect, last_arg, last_call0_tvect;
	uint32_t init_returns;
};

static uint32_t fake_m68k_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	struct m68k_fake *m = ctx;

	m->call_count++;
	m->last_tvect = tvect;
	m->last_arg = arg;
	return arg != 0 ? m->init_returns : 0;
}

static uint32_t fake_m68k_call0(void *ctx, uint32_t tvect)
{
	struct m68k_fake *m = ctx;

	m->call0_count++;
	m->last_call0_tvect = tvect;
	return 0;
}

/* A dual-architecture host (runs_m68k == 0 with m68k_call/m68k_call0): CFM-68K init and term use the 68k hooks with m68k_ctx, while
   PowerPC fragments stay on host->call. */
static void test_dual_arch(void)
{
	struct fake fk;
	struct m68k_fake mk;
	struct cfm_host h;
	struct cfm_fragments fr;
	struct cfm_connection *c68 = NULL, *cppc = NULL;
	uint8_t file68[FX68_MAX], fileppc[CAP];
	uint32_t main68 = 0, mainppc = 0, term68 = 0;
	size_t len68 = fx68_build(file68, sizeof file68, FX68_APP | FX68_TERM);
	size_t lenppc = fixture_build("lifecycle", fileppc, sizeof fileppc);

	/* 1. CFM-68K init uses m68k_call(m68k_ctx) and term uses m68k_call0(m68k_ctx), leaving host->call untouched */
	fake_init(&fk);
	memset(&mk, 0, sizeof mk);
	h = host_of(&fk);
	h.m68k_ctx = &mk;
	h.m68k_call = fake_m68k_call;
	h.m68k_call0 = fake_m68k_call0;
	cfm_fragments_init(&fr, &h);
	CHECK("dual-arch: a CFM-68K fragment loads", cfm_get_mem_fragment(&fr, file68, (uint32_t)len68, "Lib68", CFM_LOAD_REFERENCE,
		&c68, &main68) == CFM_FRAG_OK && c68 != NULL);
	CHECK("dual-arch: CFM-68K init runs via m68k_call with m68k_ctx and init block, not host->call", mk.call_count == 1
		&& mk.call0_count == 0 && mk.last_arg != 0 && mk.last_tvect == c68->fragment->entries.init.address
		&& fk.call_count == 0);
	term68 = c68->fragment->entries.term.address;
	CHECK("dual-arch: closing the CFM-68K fragment succeeds", cfm_close_connection(&fr, c68) == CFM_FRAG_OK);
	CHECK("dual-arch: CFM-68K term runs via m68k_call0 with m68k_ctx, not host->call", mk.call0_count == 1
		&& mk.last_call0_tvect == term68 && mk.call_count == 1 && fk.call_count == 0);

	/* 2. PowerPC fragment on the same dual-arch host uses host->call for both init and term */
	CHECK("dual-arch: a PowerPC fragment loads", cfm_get_mem_fragment(&fr, fileppc, (uint32_t)lenppc, "LibPPC", CFM_LOAD_REFERENCE,
		&cppc, &mainppc) == CFM_FRAG_OK && cppc != NULL);
	CHECK("dual-arch: PowerPC init uses host->call, not m68k hooks", fk.call_count == 1 && fk.call_arg[0] != 0
		&& mk.call_count == 1 && mk.call0_count == 1);
	CHECK("dual-arch: PowerPC close runs term via host->call, not m68k hooks", cfm_close_connection(&fr, cppc) == CFM_FRAG_OK
		&& fk.call_count == 2 && fk.call_arg[1] == 0 && mk.call_count == 1 && mk.call0_count == 1);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	/* 3. Nonzero signed return from CFM-68K init via m68k_call is propagated and drops the connection */
	fake_init(&fk);
	memset(&mk, 0, sizeof mk);
	mk.init_returns = (uint32_t)(int32_t)-192;
	h = host_of(&fk);
	h.m68k_ctx = &mk;
	h.m68k_call = fake_m68k_call;
	h.m68k_call0 = fake_m68k_call0;
	cfm_fragments_init(&fr, &h);
	c68 = NULL;
	CHECK("dual-arch: failed CFM-68K init returns its signed error and drops the connection",
		cfm_get_mem_fragment(&fr, file68, (uint32_t)len68, "Fail68", CFM_LOAD_REFERENCE, &c68, &main68) == -192
		&& c68 == NULL && fr.count == 0 && mk.call_count == 1 && fk.call_count == 0);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	/* 4. Dual-arch host with m68k_call0 == NULL falls back to m68k_call(..., 0) for term, not host->call */
	fake_init(&fk);
	memset(&mk, 0, sizeof mk);
	h = host_of(&fk);
	h.m68k_ctx = &mk;
	h.m68k_call = fake_m68k_call;
	h.m68k_call0 = NULL;
	cfm_fragments_init(&fr, &h);
	c68 = NULL;
	CHECK("dual-arch fallback: CFM-68K fragment loads without m68k_call0",
		cfm_get_mem_fragment(&fr, file68, (uint32_t)len68, "Fallback68", CFM_LOAD_REFERENCE, &c68, &main68) == CFM_FRAG_OK);
	CHECK("dual-arch fallback: close runs term via m68k_call with arg 0, not host->call",
		cfm_close_connection(&fr, c68) == CFM_FRAG_OK && mk.call_count == 2 && mk.last_arg == 0 && fk.call_count == 0);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);

	/* 5. release_all on a dual-arch host holding both PowerPC and CFM-68K fragments dispatches each to its own hook */
	fake_init(&fk);
	memset(&mk, 0, sizeof mk);
	h = host_of(&fk);
	h.m68k_ctx = &mk;
	h.m68k_call = fake_m68k_call;
	h.m68k_call0 = fake_m68k_call0;
	cfm_fragments_init(&fr, &h);
	CHECK("dual-arch release_all: both fragments load",
		cfm_get_mem_fragment(&fr, fileppc, (uint32_t)lenppc, "RelPPC", CFM_LOAD_REFERENCE, &cppc, &mainppc) == CFM_FRAG_OK
		&& cfm_get_mem_fragment(&fr, file68, (uint32_t)len68, "Rel68", CFM_LOAD_REFERENCE, &c68, &main68) == CFM_FRAG_OK);
	cfm_fragments_release_all(&fr);
	CHECK("dual-arch release_all: PowerPC term uses host->call and CFM-68K term uses m68k_call0",
		fr.count == 0 && fk.call_count == 2 && fk.call_arg[1] == 0 && mk.call_count == 1 && mk.call0_count == 1);
	cfm_fragments_destroy(&fr);
	fake_release(&fk);
}

int main(void)
{
	alarm(60);   /* a call that waits for a lock its own caller holds ends the test, it does not hang it */
	test_lifecycle();
	test_sections_released();
	test_disk_fragment();
	test_counts();
	test_hooks();
	test_init_reentry();
	test_release_all();
	test_release_all_owns();
	test_close_owns();
	test_dual_arch();
	test_symbols();
	test_failures();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
