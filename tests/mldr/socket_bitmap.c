// Host-side test of mldr's socket bitmap: descriptors handed out must stay unique
// while others come and go, freeing everything must leave a usable bitmap, and
// placing a descriptor must never replace one that is already open.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include "socket_bitmap.h"

#define HIGHEST 1023
#define LONG_LIVED 8
#define WAVES 200
#define MAX_WAVE_SIZE 24

static socket_bitmap_t bitmap = {
	.mutex = PTHREAD_MUTEX_INITIALIZER,
	.highest = HIGHEST,
};

static int in_use[HIGHEST + 1];

static int get(void)
{
	int fd = socket_bitmap_get(&bitmap);

	if (fd < 0 || fd > HIGHEST)
	{
		printf("FAIL: got descriptor %d\n", fd);
		exit(1);
	}
	if (in_use[fd])
	{
		printf("FAIL: descriptor %d handed out twice\n", fd);
		exit(1);
	}
	in_use[fd] = 1;
	return fd;
}

static void put(int fd)
{
	in_use[fd] = 0;
	socket_bitmap_put(&bitmap, fd);
}

// A descriptor some other code already holds at the top of the range, such as one a
// native library opened, must survive mldr placing its own sockets there.
static int test_place(void)
{
	socket_bitmap_t placing = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = 200,
	};
	int foreign[2], ours[2];
	struct stat before, after, placed_stat, ours_stat;

	if (pipe(foreign) != 0 || pipe(ours) != 0 || dup2(foreign[0], 200) != 200)
	{
		printf("FAIL: cannot set up descriptors\n");
		return 1;
	}
	fstat(200, &before);

	int placed = socket_bitmap_place(&placing, ours[0]);
	if (placed < 0 || placed == 200)
	{
		printf("FAIL: placed at %d\n", placed);
		return 1;
	}

	fstat(200, &after);
	fstat(placed, &placed_stat);
	fstat(ours[0], &ours_stat);
	if (before.st_ino != after.st_ino || placed_stat.st_ino != ours_stat.st_ino)
	{
		printf("FAIL: placing replaced a descriptor that was already open\n");
		return 1;
	}

	if (socket_bitmap_place(&placing, ours[0]) == placed)
	{
		printf("FAIL: the same descriptor was placed twice\n");
		return 1;
	}
	return 0;
}

// With the limit at the top of the slots, a descriptor held by someone else among the slots must not stop the
// ones below it from being used: F_DUPFD finds no free number above the held slot (they are all ours) and
// fails with EMFILE. Placing continues below the held slot until every free slot is used.
static int test_place_below_held_slots(void)
{
	socket_bitmap_t placing = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = 63,
	};
	struct rlimit saved, lowered;
	int held[2], ours[2];
	int status = 1;

	if (getrlimit(RLIMIT_NOFILE, &saved) != 0)
		return 1;
	lowered = saved;
	lowered.rlim_cur = 64;
	if (setrlimit(RLIMIT_NOFILE, &lowered) != 0)
	{
		printf("FAIL: cannot lower the limit\n");
		return 1;
	}

	if (pipe(held) != 0 || pipe(ours) != 0 || dup2(held[0], 61) != 61 || dup2(held[1], 60) != 60)
	{
		printf("FAIL: cannot set up descriptors\n");
		goto out;
	}

	// slots 63 and 62 are free, 61 and 60 are held, 59 and below are free again
	int expect[] = { 63, 62, 59, 58, 57 };
	for (int i = 0; i < 5; i++)
	{
		int placed = socket_bitmap_place(&placing, ours[0]);
		if (placed != expect[i])
		{
			printf("FAIL: placement %d went to %d, expected %d\n", i, placed, expect[i]);
			goto out;
		}
	}
	status = 0;
out:
	setrlimit(RLIMIT_NOFILE, &saved);
	return status;
}

// A guest that raises its limit after the start can hold every slot. A new thread still needs a socket: it goes above
// the slots, or stays where it was made when the limit was not raised. Closing it must not disturb the bitmap.
static int test_place_when_every_slot_is_held(void)
{
	socket_bitmap_t placing = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = 63,
	};
	struct rlimit saved, limit;
	int ours, held, status = 1;

	if (getrlimit(RLIMIT_NOFILE, &saved) != 0)
		return 1;
	while ((held = open("/dev/null", O_RDONLY)) >= 0 && held < 63)
		;
	if (held < 63)
	{
		printf("FAIL: cannot fill the slots\n");
		return 1;
	}
	// the new socket gets the lowest free number, which is above the slots
	ours = held > 63 ? held : open("/dev/null", O_RDONLY);

	for (int i = 0; i < 2; i++)
	{
		int placed = socket_bitmap_place(&placing, ours);
		if (placed <= 63 || placed == ours)
		{
			printf("FAIL: with every slot held, placement gave %d, expected another number above 63\n", placed);
			return 1;
		}
		close(placed);
		socket_bitmap_put(&placing, placed);
		close(40); // the second time a low number is free, which is the guest's to use
	}

	limit = saved;
	limit.rlim_cur = 64;
	if (setrlimit(RLIMIT_NOFILE, &limit) != 0)
		return 1;
	int placed = socket_bitmap_place(&placing, ours);
	if (placed != ours)
	{
		printf("FAIL: with no number free above the slots, placement gave %d, expected %d\n", placed, ours);
		goto out;
	}

	// a slot the limit no longer allows cannot be used either, and is given back
	socket_bitmap_t beyond = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = 100,
	};
	placed = socket_bitmap_place(&beyond, ours);
	if (placed != ours || socket_bitmap_get(&beyond) != 100)
	{
		printf("FAIL: with the slot above the limit, placement gave %d, expected %d\n", placed, ours);
		goto out;
	}

	// slots that become free are not lost once their number is given back
	close(63);
	socket_bitmap_put(&placing, 63);
	placed = socket_bitmap_place(&placing, ours);
	if (placed != 63)
	{
		printf("FAIL: a slot given back was not used again (got %d)\n", placed);
		goto out;
	}
	status = 0;
out:
	setrlimit(RLIMIT_NOFILE, &saved);
	return status;
}

// A descriptor inherited across exec usually already sits on the slot the new process
// hands out first. Placing it must keep it there instead of moving it off its own slot.
static int test_place_on_own_slot(void)
{
	socket_bitmap_t placing = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = 190,
	};
	int inherited[2];
	struct stat before, after;

	if (pipe(inherited) != 0 || dup2(inherited[1], 190) != 190)
	{
		printf("FAIL: cannot set up descriptors\n");
		return 1;
	}
	fstat(190, &before);

	int placed = socket_bitmap_place(&placing, 190);
	if (placed != 190)
	{
		printf("FAIL: a descriptor already on its slot was moved to %d\n", placed);
		return 1;
	}

	fstat(190, &after);
	if (before.st_ino != after.st_ino)
	{
		printf("FAIL: the descriptor on its own slot was replaced\n");
		return 1;
	}

	// the slot stays taken
	if (socket_bitmap_get(&placing) != 189)
	{
		printf("FAIL: the slot of a descriptor placed in place was handed out again\n");
		return 1;
	}
	return 0;
}

// The bitmap is allocated whole on first use and never reallocated or freed afterwards: the child of a fork
// releases the parent's descriptors through socket_bitmap_put() before the host's malloc locks are in a known
// state, and a realloc() or free() there can wait forever for a lock another thread of the parent held at the fork.
static int test_allocation_is_stable(void)
{
	socket_bitmap_t stable = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = 255,
	};
	int fds[100];

	fds[0] = socket_bitmap_get(&stable);
	uint8_t* first = stable.bits;
	if (first == NULL)
	{
		printf("FAIL: no bitmap after the first descriptor\n");
		return 1;
	}
	for (int i = 1; i < 100; i++)
		fds[i] = socket_bitmap_get(&stable);
	if (stable.bits != first)
	{
		printf("FAIL: the bitmap moved while it grew\n");
		return 1;
	}
	for (int i = 0; i < 100; i++)
		socket_bitmap_put(&stable, fds[i]);
	if (stable.bits != first)
	{
		printf("FAIL: the bitmap was reallocated or freed while it emptied\n");
		return 1;
	}
	return 0;
}

// With no explicit top, the numbers count down from the soft descriptor limit, but never from above 16384:
// the kernel sizes a process's descriptor table to its highest descriptor, and a limit of hundreds of thousands
// made every process carry a table of megabytes.
static int test_default_top_is_capped(void)
{
	struct rlimit saved, raised;
	socket_bitmap_t fresh = {
		.mutex = PTHREAD_MUTEX_INITIALIZER,
		.highest = -1,
	};

	if (getrlimit(RLIMIT_NOFILE, &saved) != 0)
	{
		printf("FAIL: getrlimit\n");
		return 1;
	}
	raised = saved;
	raised.rlim_cur = saved.rlim_max == RLIM_INFINITY || saved.rlim_max > 100000 ? 100000 : saved.rlim_max;
	if (raised.rlim_cur < 16384 || setrlimit(RLIMIT_NOFILE, &raised) != 0)
	{
		printf("skipped: the descriptor limit cannot be raised above 16384 here\n");
		return 0;
	}
	int fd = socket_bitmap_get(&fresh);
	setrlimit(RLIMIT_NOFILE, &saved);
	if (fd != 16383)
	{
		printf("FAIL: the first descriptor with a limit of %llu is %d, not 16383\n", (unsigned long long) raised.rlim_cur, fd);
		return 1;
	}
	return 0;
}

int main(void)
{
	int keepers[LONG_LIVED];

	for (int i = 0; i < LONG_LIVED; i++)
		keepers[i] = get();

	// Waves of every size, freed in the order they were handed out, so the bitmap
	// grows and shrinks across byte boundaries while the first entries stay in use.
	for (int wave = 0; wave < WAVES; wave++)
	{
		int fds[MAX_WAVE_SIZE];
		const int count = 1 + wave % MAX_WAVE_SIZE;

		for (int i = 0; i < count; i++)
			fds[i] = get();
		for (int i = 0; i < count; i++)
			put(fds[i]);
	}

	// Descriptors the bitmap never handed out are ignored.
	socket_bitmap_put(&bitmap, HIGHEST + 1);
	socket_bitmap_put(&bitmap, 3);

	for (int i = 0; i < LONG_LIVED; i++)
		put(keepers[i]);

	// the allocation stays once made (no realloc / free after the first get: fork-safe)
	if (bitmap.bit_length != 0)
	{
		printf("FAIL: %zu entries left after freeing everything\n", bitmap.bit_length);
		return 1;
	}
	if (get() != HIGHEST)
	{
		printf("FAIL: the bitmap does not start over once empty\n");
		return 1;
	}

	if (test_place() != 0)
		return 1;
	if (test_place_on_own_slot() != 0)
		return 1;
	if (test_place_below_held_slots() != 0)
		return 1;
	if (test_allocation_is_stable() != 0)
		return 1;
	if (test_default_top_is_capped() != 0)
		return 1;
	if (test_place_when_every_slot_is_held() != 0)
		return 1;

	printf("socket_bitmap: OK\n");
	return 0;
}
