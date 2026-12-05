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

static void test_fork(void)
{
	emu_hostobj32_fork_lock();
	const pid_t pid = fork();
	if (pid == 0) {
		emu_hostobj32_fork_unlock(true);
		const uint32_t blk = emu_arena32_alloc(24, 0);
		_exit(blk != 0 && emu_arena32_free(blk, false) == EMU_ARENA32_FREED ? 0 : 1);
	}
	emu_hostobj32_fork_unlock(false);
	int status = 0;
	waitpid(pid, &status, 0);
	const uint32_t blk = emu_arena32_alloc(24, 0);
	check(pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 && blk != 0,
		"the arena lock is usable in the child after fork reset and in the parent after unlock");
	emu_arena32_free(blk, false);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	test_arena();
	test_fork();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
