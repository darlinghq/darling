/* SPDX-License-Identifier: GPL-3.0-only */
/* randprobe: rand() checkpoints for several seeds (the host's sequence is the reference) and fixed values for seed 1 (Park and Miller's
 * minimal standard, a = 16807, m = 2^31 - 1). QUIRK: a zero state behaves as 123459876; evidence: black-box on macOS 26.1 (tier 2). */
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
	static const unsigned seeds[] = { 1, 0, 2147483647u, 7, 2147483646u, 2147483648u, 3000000000u, 4294967294u, 4294967295u };
	int bad = 0;
	printf("first draws without srand: %d %d\n", rand(), rand());
	for (unsigned s = 0; s < sizeof seeds / sizeof *seeds; s++) {
		srand(seeds[s]);
		printf("seed %u:", seeds[s]);
		for (int i = 1; i <= 1000000; i++) {
			int r = rand();
			if (i <= 3 || i == 1000 || i == 1000000) printf(" #%d=%d", i, r);
			if (seeds[s] == 1 && ((i == 1 && r != 16807) || (i == 2 && r != 282475249) || (i == 1000 && r != 522329230) || (i == 1000000 && r != 1227283347))) bad = 1;
		}
		printf("\n");
	}
	printf("status %d\n", bad);
	return bad;
}
