/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_file_load (cfm_file.c) on files in the temporary directory, over the real POSIX host (mmap below 4 GiB): what it
   refuses and what it hands back for a bare container and for the data fork of a MacBinary file. The bytes are read back
   from the memory the launcher gave them, where the guest address is the host address. */
#define _GNU_SOURCE
#include "cfm_file.h"
#include "cfm_host_posix.h"
#include "cfm_low_probe.h"
#include "cfm_test.h"
#include "cfm_tmp.h"

#include <sys/stat.h>

enum { HINT = 0x50000000u, HINT_STEP = 0x01000000u, WIN_HINT = 0x00100000u };
#define WIN_SIZE (64ULL * 1024 * 1024)

static struct cfm_posix posix_state;
static int windowed;
static unsigned map_calls;
static uint32_t last_map_length;
static int (*real_map)(void *ctx, uint32_t length, uint8_t **host, uint32_t *address);

static uint32_t fake_call(uint32_t tvect, uint32_t arg)
{
	(void)tvect; (void)arg;
	return 0;
}

static int counting_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	map_calls++;
	last_map_length = length;
	return real_map(ctx, length, host, address);
}

/* A host whose maps are in a range of their own, and a count of them */
static void new_host(struct cfm_host *h)
{
	static uintptr_t hint = HINT;

	if (windowed) {
		cfm_posix_destroy_window(&posix_state);
		if (!cfm_posix_init_window(&posix_state, WIN_SIZE, WIN_HINT, fake_call, h)) {
			CHECK("windowed host init succeeds", 0);
			exit(1);
		}
		CHECK("windowed host init succeeds", 1);
	} else {
		cfm_posix_init(&posix_state, hint, fake_call, h);
		hint += HINT_STEP;
	}
	real_map = h->map;
	h->map = counting_map;
	map_calls = 0;
}

static int load(const char *path, const struct cfm_host *h, struct cfm_file *f, char *err, size_t cap)
{
	memset(f, 0, sizeof *f);
	return cfm_file_load(path, h, f, err, cap);
}

static int mapped_at(uintptr_t address)
{
#ifdef __APPLE__
	char perms[8];

	return cfm_test_region_perms(address, perms)[0] != 0;
#else
	FILE *f = fopen("/proc/self/maps", "r");
	char line[512];
	int found = 0;

	while (f != NULL && fgets(line, sizeof line, f) != NULL) {
		unsigned long lo, hi;

		if (sscanf(line, "%lx-%lx", &lo, &hi) == 2 && lo <= address && address < hi) {
			found = 1;
			break;
		}
	}
	if (f != NULL)
		fclose(f);
	return found;
#endif
}

static void test_refusals(void)
{
	struct cfm_host h;
	struct cfm_file f;
	char path[TMP_PATH], err[200];
	uint8_t text[] = "just some text, which is not a container\n", tag[] = "Joy!pewf", big[MACBINARY_HEADER + 4];
	FILE *fp;

	new_host(&h);
	snprintf(path, sizeof path, "%s/missing", tmp_dir);
	CHECK("a file that does not exist", !load(path, &h, &f, err, sizeof err) && !f.regular
		&& strcmp(err, "cannot open: No such file or directory") == 0);
	CHECK("a directory", !load(tmp_dir, &h, &f, err, sizeof err) && !f.regular && strcmp(err, "not a regular file") == 0);
	snprintf(path, sizeof path, "%s/fifo", tmp_dir);
	tmp_remember(path);
	CHECK("a FIFO is refused, not waited for", mkfifo(path, 0600) == 0 && !load(path, &h, &f, err, sizeof err) && !f.regular
		&& strcmp(err, "not a regular file") == 0);
	tmp_write("empty", text, 0, path);
	CHECK("an empty file", !load(path, &h, &f, err, sizeof err) && f.regular && strcmp(err, "empty file") == 0);
	snprintf(path, sizeof path, "%s/huge", tmp_dir);
	tmp_remember(path);
	fp = fopen(path, "wb");  /* a sparse file of 4 GiB, too large for a guest whose regions are below 4 GiB */
	CHECK("a file of 4 GiB does not fit the guest", fp != NULL && ftruncate(fileno(fp), (off_t)1 << 32) == 0 && fclose(fp) == 0
		&& !load(path, &h, &f, err, sizeof err) && strstr(err, "do not fit the 32-bit guest") != NULL);
	CHECK("and nothing was mapped for any of them", map_calls == 0);
	tmp_write("text", text, sizeof text, path);
	{
		uintptr_t at = posix_state.next;
		uint8_t *host = cfm_posix_guest_to_host(&posix_state, (uint32_t)at);
		CHECK("a text file", !load(path, &h, &f, err, sizeof err) && strcmp(err, "neither a PEF container nor a MacBinary file") == 0);
		CHECK("a non-PEF file unmaps its guest pages before returning",
			host != NULL && !mapped_at((uintptr_t)host) && posix_state.next == at);
	}
	tmp_write("short", tag, 4, path);
	CHECK("a file shorter than a tag", !load(path, &h, &f, err, sizeof err) && strstr(err, "neither") != NULL);
	tmp_write("badtag", tag, 8, path);
	CHECK("a file with another tag", !load(path, &h, &f, err, sizeof err) && strstr(err, "neither") != NULL);
	memset(big, 0, sizeof big);  /* a MacBinary header whose data fork runs past the end of the file */
	big[1] = 1; big[2] = 'x'; big[86] = 200;
	tmp_write("longfork", big, sizeof big, path);
	{
		uintptr_t at = posix_state.next;
		uint8_t *host = cfm_posix_guest_to_host(&posix_state, (uint32_t)at);
		CHECK("a MacBinary data fork past the end of the file", !load(path, &h, &f, err, sizeof err) && strstr(err, "neither") != NULL);
		CHECK("a rejected MacBinary data fork unmaps its guest pages",
			host != NULL && !mapped_at((uintptr_t)host) && posix_state.next == at);
	}
	CHECK("an error that does not fit its buffer is cut, not overrun", !load(path, &h, &f, err, 8) && strlen(err) == 7);
}

static void test_contents(void)
{
	struct cfm_host h;
	struct cfm_file f;
	char path[TMP_PATH], err[200];
	uint8_t pef[5000], wrapped[MACBINARY_HEADER + 5000 + MACBINARY_TRAILER];
	unsigned i;

	memcpy(pef, "Joy!peffpwpc", 12);
	for (i = 12; i < sizeof pef; i++)
		pef[i] = (uint8_t)(i * 7);
	new_host(&h);
	tmp_write("bare", pef, sizeof pef, path);
	CHECK("a bare container loads", load(path, &h, &f, err, sizeof err) && f.length == sizeof pef);
	CHECK("and has no resource fork of its own to hand back", f.fork == NULL && f.fork_length == 0 && !f.wrapped);
	CHECK("in one region of whole pages", map_calls == 1 && last_map_length == 2 * CFM_PAGE_SIZE);
	CHECK("whose guest address translates to host, with the file's bytes",
		cfm_posix_guest_to_host(&posix_state, f.address) == f.data && memcmp(f.data, pef, sizeof pef) == 0);
	tmp_write("page", pef, CFM_PAGE_SIZE, path);
	new_host(&h);
	CHECK("a file of exactly a page takes a page", load(path, &h, &f, err, sizeof err) && last_map_length == CFM_PAGE_SIZE);
	tmp_write("page1", pef, CFM_PAGE_SIZE + 1, path);
	new_host(&h);
	CHECK("one byte more takes two", load(path, &h, &f, err, sizeof err) && last_map_length == 2 * CFM_PAGE_SIZE);

	new_host(&h);
	tmp_write("fork", wrapped, tmp_macbinary(wrapped, pef, sizeof pef), path);
	CHECK("a MacBinary file loads", load(path, &h, &f, err, sizeof err));
	CHECK("as its data fork alone", f.length == sizeof pef && memcmp(f.data, pef, sizeof pef) == 0);
	CHECK("whose guest address is that of the fork, past the header",
		cfm_posix_guest_to_host(&posix_state, f.address) == f.data && f.address % CFM_PAGE_SIZE == MACBINARY_HEADER);
	CHECK("with no resource fork when the header says none, which is not the same as a bare file", f.fork == NULL && f.fork_length == 0 && f.wrapped);
	CHECK("a region the host cannot give is an error",
		(posix_state.next = windowed ? (uintptr_t)posix_state.window_size : (uintptr_t)1 << 32, !load(path, &h, &f, err, sizeof err))
		&& strstr(err, "cannot map") != NULL);
}

/* The resource fork of a MacBinary file is found after the data fork's padding, and the file that is cut inside it is refused */
static void test_resource_fork(void)
{
	struct cfm_host h;
	struct cfm_file f;
	char path[TMP_PATH], err[200];
	uint8_t pef[5000], rsrc[300], forked[MACBINARY_HEADER + 5120 + sizeof rsrc + MACBINARY_TRAILER];
	size_t len;
	unsigned i;

	memcpy(pef, "Joy!peffpwpc", 12);
	for (i = 12; i < sizeof pef; i++)
		pef[i] = (uint8_t)(i * 7);
	for (i = 0; i < sizeof rsrc; i++)
		rsrc[i] = (uint8_t)(i * 3 + 1);
	len = tmp_macbinary_forked(forked, pef, sizeof pef, rsrc, sizeof rsrc);
	tmp_write("forked", forked, len, path);
	new_host(&h);
	CHECK("a MacBinary file with a resource fork loads", load(path, &h, &f, err, sizeof err));
	CHECK("its data fork is the container, not the resource fork", f.length == sizeof pef && memcmp(f.data, pef, sizeof pef) == 0);
	CHECK("its resource fork is handed back whole, from after the padding of the data fork",
		f.fork != NULL && f.fork_length == sizeof rsrc && memcmp(f.fork, rsrc, sizeof rsrc) == 0 && f.fork == f.data + 5120 && f.wrapped);
	tmp_write("cutfork", forked, len - MACBINARY_TRAILER - 1, path);
	new_host(&h);
	{
		uintptr_t at = posix_state.next;
		uint8_t *host = cfm_posix_guest_to_host(&posix_state, (uint32_t)at);
		CHECK("a file cut inside the resource fork is refused", !load(path, &h, &f, err, sizeof err) && !f.regular
			&& strcmp(err, "the MacBinary file ends inside its resource fork") == 0);
		CHECK("a file cut inside the resource fork unmaps its guest pages",
			host != NULL && !mapped_at((uintptr_t)host) && posix_state.next == at);
	}
	tmp_write("exactfork", forked, len - MACBINARY_TRAILER, path);
	new_host(&h);
	CHECK("a file that ends where the resource fork does is not", load(path, &h, &f, err, sizeof err) && f.fork_length == sizeof rsrc);
}

int main(void)
{
	if (!cfm_test_probe_low_space(HINT))
		windowed = 1;
	tmp_init("cfm_file");
	test_refusals();
	test_contents();
	test_resource_fork();
	cfm_posix_destroy_window(&posix_state);
	tmp_cleanup();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
