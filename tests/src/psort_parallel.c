// psort, psort_b and psort_r must give qsort's result. From 2000 elements on they split the work between libdispatch
// workers when the commpage reports more than one CPU, also while other threads sort.
//
//   xcrun clang -fblocks tests/src/psort_parallel.c -o psort_parallel && ./psort_parallel
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// set when a comparison runs on another thread than the main one
static volatile bool off_main;

static int compare(const void* a, const void* b)
{
	if (!pthread_main_np())
		off_main = true;
	const uint32_t x = *(const uint32_t*) a, y = *(const uint32_t*) b;
	return (x > y) - (x < y);
}

static int compare_r(void* context, const void* a, const void* b)
{
	(void) context;
	return compare(a, b);
}

// 1 if every variant matches qsort on `count` elements, many of them equal
static int sorts(size_t count, uint32_t seed, bool expect_workers)
{
	const size_t bytes = count * sizeof(uint32_t);
	uint32_t* input = malloc(bytes);
	uint32_t* expected = malloc(bytes);
	uint32_t* result = malloc(bytes);
	if (!input || !expected || !result) {
		printf("FAIL: out of memory\n");
		exit(1);
	}

	uint32_t state = seed;
	for (size_t i = 0; i < count; i++) {
		state = state * 1664525u + 1013904223u;
		input[i] = (state >> 8) % (uint32_t)(count / 2);
	}
	memcpy(expected, input, bytes);
	qsort(expected, count, sizeof(uint32_t), compare);

	int ok = 1;
	for (int variant = 0; variant < 3; variant++) {
		memcpy(result, input, bytes);
		if (expect_workers)
			off_main = false;
		if (variant == 0)
			psort(result, count, sizeof(uint32_t), compare);
		else if (variant == 1)
			psort_b(result, count, sizeof(uint32_t), ^(const void* a, const void* b) { return compare(a, b); });
		else
			psort_r(result, count, sizeof(uint32_t), NULL, compare_r);
		if (memcmp(result, expected, bytes) != 0) {
			printf("FAIL: %s, %zu elements, seed %u\n", variant == 0 ? "psort" : variant == 1 ? "psort_b" : "psort_r",
				count, seed);
			ok = 0;
		}
		if (expect_workers && !off_main) {
			printf("FAIL: variant %d sorted %zu elements on the calling thread only\n", variant, count);
			ok = 0;
		}
	}

	free(input);
	free(expected);
	free(result);
	return ok;
}

int main(void)
{
	const long cpus = sysconf(_SC_NPROCESSORS_ONLN);
	printf("%ld CPUs\n", cpus);
	__block int failures = 0;
	failures += !sorts(5000, 1, cpus > 1);
	failures += !sorts(200000, 2, cpus > 1);

	dispatch_apply(16, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t i) {
		if (!sorts(i % 2 ? 200000 : 5000, (uint32_t) i + 3, false))
			__sync_fetch_and_add(&failures, 1);
	});

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
