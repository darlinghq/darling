/* SPDX-License-Identifier: GPL-3.0-only */
/* strerror table checks that hold on any libc whose conventional texts match: count, no empty or repeated entry, the kept texts, the
 * out-of-range format. Prints no table text, so ours and the host's output are identical. Usage: strerr_probe KEPT_TSV [OWN_TSV]
 * (OWN_TSV is our golden wording, so only ours may be given it). */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT 108

static int bad;
static void fail(const char *what, int n) { printf("FAIL %s %d\n", what, n); bad = 1; }

static int list(const char *path, const char *what) /* rows N<TAB>text must equal strerror(N); returns the row count */
{
	FILE *fp = fopen(path, "r");
	if (!fp) { printf("FAIL cannot open %s\n", path); exit(1); }
	char line[128]; int rows = 0;
	while (fgets(line, sizeof line, fp)) {
		char *tab = strchr(line, '\t'), *nl = strchr(line, '\n');
		if (!tab || !nl) { fail("bad list line", rows); continue; }
		*tab = 0; *nl = 0; int n = atoi(line);
		if (n < 0 || n >= COUNT || strcmp(strerror(n), tab + 1) != 0) fail(what, n);
		rows++;
	}
	fclose(fp);
	return rows;
}

static void r_row(int e, size_t n) /* strerror_r into a 64 byte buffer of 'X': return value, the text written, a guard byte, errno untouched */
{
	char b[64];
	memset(b, 'X', sizeof b);
	errno = 77;
	int r = strerror_r(e, b, n);
	printf("strerror_r(%d, %zu) = %d [%.*s] guard %d errno %d\n", e, n, r, (int)n, b, b[n] == 'X', errno);
}

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	for (int e = 0; e < COUNT; e++) {
		const char *s = strerror(e);
		if (!s || !*s || strncmp(s, "Unknown error", 13) == 0) { fail("missing entry", e); continue; }
		if (strlen(s) > 47) fail("too long", e);
		for (int f = 0; f < e; f++) if (strcmp(s, strerror(f)) == 0) fail("repeats an earlier entry", e);
	}
	int kept = list(argv[1], "kept text differs"), own = argc > 2 ? list(argv[2], "own text differs") : -1;
	int odd[] = { COUNT, COUNT + 1, 1000, -1, INT_MAX, INT_MIN };
	for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++) {
		char want[40]; snprintf(want, sizeof want, "Unknown error: %d", odd[i]);
		if (strcmp(strerror(odd[i]), want) != 0) fail("unknown format", odd[i]);
	}
	for (size_t n = 0; n < 4; n++) r_row(2, n);
	r_row(2, 24); r_row(2, 25); r_row(2, 26); r_row(2, 64); r_row(22, 18); r_row(22, 17);
	for (size_t n = 0; n < 3; n++) r_row(9999, n);
	r_row(9999, 5); r_row(9999, 64); r_row(-1, 64);
	printf("entries %d distinct, kept %d, unknown format ok, status %d\n", COUNT, kept, bad);
	if (own >= 0) printf("own %d status %d\n", own, bad);
	return bad;
}
