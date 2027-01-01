// SPDX-License-Identifier: GPL-3.0-only
// hog MB: a guest that touches MB megabytes in steps of 10, then sleeps
#include <sys/mman.h>
#include <unistd.h>
int main(int c, char **v) { long mb = 0; for (char *p = c > 1 ? v[1] : "0"; *p; p++) mb = mb * 10 + *p - '0';
	for (long i = 0; i < mb; i += 10) { char *q = mmap(0, 10 << 20, 3, MAP_PRIVATE | MAP_ANON, -1, 0); if (q == (char *)-1) return 9; for (long k = 0; k < 10 << 20; k += 4096) q[k] = (char)k | 1; usleep(20000); }
	for (;;) sleep(5); }
