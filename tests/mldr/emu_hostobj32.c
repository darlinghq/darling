#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostobj32.h"

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void test_arena(void)
{
	const uint32_t a = emu_arena32_alloc(100, 0);
	check(a >= EMU_GUEST32_WINDOW_LO && a < EMU_GUEST32_WINDOW_HI - 112u && a % 16u == 0, "arena block is below 4 GiB, aligned and in the guest window");
	const uint8_t* p = (const uint8_t*)(uintptr_t)a;
	check(p[0] == 0 && p[99] == 0, "arena block is zeroed");
	errno = 0;
	int bad_ok = emu_arena32_alloc(0, 0) == 0 && errno == EINVAL;
	errno = 0;
	bad_ok &= emu_arena32_alloc(8, 0x80) == 0 && errno == EINVAL;
	errno = 0;
	bad_ok &= emu_arena32_alloc((size_t)1 << 31, 0) == 0 && errno == ENOMEM;
	check(bad_ok, "size 0 and unknown flags fail with EINVAL, a block over 1 GiB with ENOMEM");
	const uint32_t gig = emu_arena32_alloc(1u << 30, 0);
	errno = 0;
	check(gig != 0 && emu_arena32_alloc((1u << 30) + 1u, 0) == 0 && errno == ENOMEM && emu_arena32_free(gig, false) == EMU_ARENA32_FREED,
		"a 1 GiB block is allowed and one byte more is not");

	check(emu_arena32_free(0x1234, false) == EMU_ARENA32_NOT_ARENA, "free of a non-arena pointer is ignored");
	check(emu_arena32_free(a + 16u, false) == EMU_ARENA32_NOT_ARENA, "a pointer inside a block is not a block");
	check(emu_arena32_free(a, false) == EMU_ARENA32_FREED && emu_arena32_free(a, false) == EMU_ARENA32_DOUBLE_FREE,
		"a block frees once and a second free is detected");

	// A guest-forged header inside a live block must not make the pointer after it valid.
	const uint32_t big = emu_arena32_alloc(256, 0);
	memset((void*)(uintptr_t)big, 0xa5, 256);
	check(emu_arena32_free(big + 64u, false) == EMU_ARENA32_NOT_ARENA && emu_arena32_free(big, false) == EMU_ARENA32_FREED,
		"a forged inner pointer is rejected and the real block still frees");

	const uint32_t sh = emu_arena32_alloc(48, EMU_ARENA32_SHADOW);
	check(sh != 0 && emu_arena32_free(sh, false) == EMU_ARENA32_SHADOW_REFUSED, "guest free of a shadow block is refused");
	memset((void*)(uintptr_t)sh, 0xff, 48);
	check(emu_arena32_free(sh, true) == EMU_ARENA32_FREED, "the host owner frees a shadow block");

	const uint32_t again = emu_arena32_alloc(40, 0);
	const uint8_t* ap = (const uint8_t*)(uintptr_t)again;
	int zero = 1;
	for (unsigned i = 0; i < 48; i++)
		zero &= ap[i] == 0;
	check(again == sh && zero, "a freed block of the same size is reused and zeroed again");
	emu_arena32_free(again, false);

	const uint32_t huge = emu_arena32_alloc(200000, 0);
	check(huge != 0 && emu_arena32_free(huge, false) == EMU_ARENA32_FREED, "a block larger than the chunk size maps its own chunk");
}

#define OTHER_KIND ((enum emu_shadow_kind)2) // a kind no production code uses
#define GET(addr) emu_arena32_shadow_get(addr, EMU_SHADOW_X11_DISPLAY, &host, NULL)

static void test_shadow_registry(void)
{
	int obj;
	void* host = &obj;
	uint32_t link = 0;
	const uint32_t d = emu_arena32_alloc_shadow(176, EMU_SHADOW_X11_DISPLAY, &obj, 0x1234);
	const uint32_t next = emu_arena32_alloc_shadow(176, EMU_SHADOW_X11_DISPLAY, &obj, 0);
	const uint32_t other = emu_arena32_alloc_shadow(176, OTHER_KIND, &obj, 0);
	const uint32_t screen = emu_arena32_alloc(80, EMU_ARENA32_SHADOW), plain = emu_arena32_alloc(176, 0);
	const uint32_t token = emu_handle32_get(&obj);
	host = NULL;
	check(d != 0 && emu_arena32_shadow_get(d, EMU_SHADOW_X11_DISPLAY, &host, &link) && host == &obj && link == 0x1234 && GET(d),
		"a live shadow returns its host object and link, and the link is optional");
	host = &obj;
	check(!GET(d + 16u) && !GET(screen) && !GET(plain) && !GET(token) && !GET(0) && host == &obj,
		"an inner pointer (with another shadow after it), a Screen shadow, a plain block, a handle token and 0 are all refused");
	check(!GET(other) && emu_arena32_shadow_get(other, OTHER_KIND, &host, NULL) && !emu_arena32_shadow_get(d, OTHER_KIND, &host, NULL) &&
		!emu_arena32_shadow_get(d, 0, &host, NULL) && !emu_arena32_shadow_get(plain, 0, &host, NULL),
		"a shadow is found only under the kind it was made with, and kind 0 finds no block, not even a plain one");
	errno = 0;
	int bad = emu_arena32_alloc_shadow(16, EMU_SHADOW_X11_DISPLAY, NULL, 0) == 0 && errno == EINVAL;
	errno = 0;
	bad &= emu_arena32_alloc_shadow(16, 0, &obj, 0) == 0 && errno == EINVAL;
	check(bad, "a shadow with no host object or no kind fails with EINVAL");
	check(emu_arena32_free(d, true) == EMU_ARENA32_FREED && !GET(d), "a freed shadow is refused");
	const uint32_t reused = emu_arena32_alloc(176, 0);
	check(reused == d && !GET(reused), "a freed shadow's block reused as a plain block is not a shadow");
	emu_arena32_free(reused, false);
	emu_arena32_free(next, true);
	emu_arena32_free(other, true);
	emu_arena32_free(plain, false);
	emu_arena32_free(screen, true);
	emu_handle32_release(token);
}

static void test_handles(void)
{
	int x, y;
	const uint32_t tx = emu_handle32_get(&x), ty = emu_handle32_get(&y);
	check(tx != 0 && ty != 0 && tx != ty, "distinct host pointers get distinct nonzero tokens");
	check(emu_handle32_get(&x) == tx, "the same host pointer dedupes to the same token");
	check(emu_handle32_lookup(tx) == &x && emu_handle32_lookup(ty) == &y, "lookup returns the host pointer");
	check(emu_handle32_lookup(0) == NULL && !emu_handle32_release(0), "token 0 is never valid");
	errno = 0;
	check(emu_handle32_get(NULL) == 0 && errno == EINVAL, "NULL has no token");

	const uint32_t blk = emu_arena32_alloc(32, 0);
	check(tx < EMU_GUEST32_WINDOW_LO && blk >= EMU_GUEST32_WINDOW_LO && emu_handle32_lookup(blk) == NULL,
		"tokens lie below the guest window and an arena pointer is not a token");
	emu_arena32_free(blk, false);
	check(emu_arena32_free(tx, false) == EMU_ARENA32_NOT_ARENA, "a token passed to the arena free is ignored");
	check(emu_handle32_release(tx), "release of a live token succeeds");
	check(emu_handle32_lookup(tx) == NULL && !emu_handle32_release(tx), "a released token is invalid");
	const uint32_t tx2 = emu_handle32_get(&x);
	check(tx2 != 0 && tx2 != tx && (tx2 & 0x1fffu) != (tx & 0x1fffu), "a released slot is not reused while others are free");
	check(emu_handle32_lookup(tx) == NULL && emu_handle32_lookup(tx2) == &x, "the stale token is rejected, the new one works");
	check(emu_handle32_lookup(tx & ~0x1fffu) == NULL && emu_handle32_lookup(0x1fffu) == NULL, "forged tokens are rejected");
	emu_handle32_release(tx2);
	emu_handle32_release(ty);

	// One live handle at a time: the slot comes round again after 4096 cycles, with a newer generation.
	const uint32_t first = emu_handle32_get(&x);
	int cycle_ok = 1, came_round = 0;
	emu_handle32_release(first);
	for (unsigned i = 0; i < 2 * 4096 + 3; i++) {
		const uint32_t t = emu_handle32_get(&x);
		came_round |= (t & 0x1fffu) == (first & 0x1fffu);
		cycle_ok &= t != first && emu_handle32_lookup(first) == NULL && emu_handle32_lookup(t) == &x;
		emu_handle32_release(t);
	}
	check(cycle_ok && came_round, "a token from the first of 8195 get/release cycles never validates again");

	static char objs[4097];
	uint32_t tok[4096];
	int full_ok = 1;
	for (unsigned i = 0; i < 4096; i++) {
		tok[i] = emu_handle32_get(&objs[i]);
		full_ok &= tok[i] != 0 && tok[i] < EMU_GUEST32_WINDOW_LO;
	}
	errno = 0;
	full_ok &= emu_handle32_get(&objs[4096]) == 0 && errno == ENOMEM;
	for (unsigned i = 0; i < 4096; i++)
		full_ok &= emu_handle32_release(tok[i]);
	check(full_ok, "a full table fails with ENOMEM and every token stays below the guest window");
}

static void test_fork(void)
{
	int x;
	const uint32_t tok = emu_handle32_get(&x);
	emu_hostobj32_fork_lock();
	const pid_t pid = fork();
	if (pid == 0) {
		emu_hostobj32_fork_unlock(true);
		const uint32_t blk = emu_arena32_alloc(24, 0);
		_exit(blk != 0 && emu_arena32_free(blk, false) == EMU_ARENA32_FREED && emu_handle32_lookup(tok) == &x ? 0 : 1);
	}
	emu_hostobj32_fork_unlock(false);
	int status = 0;
	waitpid(pid, &status, 0);
	const uint32_t blk = emu_arena32_alloc(24, 0);
	check(pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 && blk != 0 && emu_handle32_release(tok),
		"both locks are usable in the child after fork reset and in the parent after unlock");
	emu_arena32_free(blk, false);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	test_arena();
	test_shadow_registry();
	test_handles();
	test_fork();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
