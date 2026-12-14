// SPDX-License-Identifier: GPL-3.0-only
// rand and srand: Park and Miller's minimal standard generator (a = 16807, m = 2^31 - 1, CACM 1988), seeded with 1 like the platform's.
#ifdef __aarch64__ // only the arm64 libSystem exports these
#include <stdint.h>

static uint32_t state = 1;

void srand(unsigned seed) { state = seed; }

int rand(void)
{
	// QUIRK: a zero state behaves as 123459876. Evidence: black-box on macOS 26.1 (tier 2). Test: corpus randprobe, gsortcfg -s 0.
	if (state == 0) state = 123459876;
	return (int)(state = (uint32_t)((uint64_t)state * 16807 % 2147483647));
}
#endif
