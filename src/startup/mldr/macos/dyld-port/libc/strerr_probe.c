/* SPDX-License-Identifier: GPL-3.0-only */
/* strerror table checks that hold on any libc whose conventional texts match: count, no empty or repeated entry, the kept texts, the
 * out-of-range format. Prints no table text, so ours and the host's output are identical. Usage: strerr_probe KEPT_TSV */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT 108

static int bad;
static void fail(const char *what, int n) { printf("FAIL %s %d\n", what, n); bad = 1; }

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	for (int e = 0; e < COUNT; e++) {
		const char *s = strerror(e);
		if (!s || !*s || strncmp(s, "Unknown error", 13) == 0) { fail("missing entry", e); continue; }
		if (strlen(s) > 47) fail("too long", e);
		for (int f = 0; f < e; f++) if (strcmp(s, strerror(f)) == 0) fail("repeats an earlier entry", e);
	}
	FILE *fp = fopen(argv[1], "r");
	if (!fp) { printf("FAIL cannot open %s\n", argv[1]); return 1; }
	char line[128]; int kept = 0;
	while (fgets(line, sizeof line, fp)) {
		char *tab = strchr(line, '\t'), *nl = strchr(line, '\n');
		if (!tab || !nl) { fail("bad list line", kept); continue; }
		*tab = 0; *nl = 0; int n = atoi(line);
		if (n < 1 || n >= COUNT || strcmp(strerror(n), tab + 1) != 0) fail("kept text differs", n);
		kept++;
	}
	fclose(fp);
	int odd[] = { COUNT, COUNT + 1, 1000, -1, INT_MAX, INT_MIN };
	for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++) {
		char want[40]; snprintf(want, sizeof want, "Unknown error: %d", odd[i]);
		if (strcmp(strerror(odd[i]), want) != 0) fail("unknown format", odd[i]);
	}
	printf("entries %d distinct, kept %d, unknown format ok, status %d\n", COUNT, kept, bad);
	return bad;
}
