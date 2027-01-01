// SPDX-License-Identifier: GPL-3.0-only
// Unit test of dmac_bplist_exec: each case file of DIR (bplist_gen.py --all) is read into a heap buffer of exactly its
// size and must give the answer its MANIFEST line names. Built with ASan and UBSan by bplist_unit.sh, so an
// out-of-bounds read that still ends in the right message is a failure too. COUNT is the number of cases that must have run.
#include "dmac_bundle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
	char path[4096], line[1024];
	int bad = 0, n = 0;
	if (argc != 3) return 2;
	snprintf(path, sizeof path, "%s/MANIFEST", argv[1]);
	FILE *m = fopen(path, "r");
	if (!m) { perror(path); return 2; }
	while (fgets(line, sizeof line, m)) {
		char *nl = strchr(line, '\n'), *t1 = strchr(line, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
		if (!nl || !t2) { fprintf(stderr, "FAIL: bad MANIFEST line\n"); return 2; }
		*nl = 0; *t1 = 0; *t2 = 0;
		const char *kind = t1 + 1, *want = t2 + 1;
		snprintf(path, sizeof path, "%s/%s", argv[1], line);
		FILE *f = fopen(path, "rb");
		if (!f) { perror(path); return 2; }
		fseek(f, 0, SEEK_END); long sz = ftell(f); rewind(f);
		unsigned char *b = malloc(sz ? (size_t)sz : 1);
		if (fread(b, 1, (size_t)sz, f) != (size_t)sz) return 2;
		fclose(f);
		char out[256]; const char *why = NULL;
		int r = dmac_bplist_exec(b, (size_t)sz, out, sizeof out, &why);
		free(b);
		int ok = kind[0] == 'o' ? r == 0 && strcmp(out, want) == 0 : r != 0 && why && strstr(why, want);
		if (!ok) { printf("FAIL: %s: r=%d '%s' want %s '%s'\n", line, r, r ? why ? why : "?" : out, kind, want); bad = 1; }
		n++;
	}
	if (n == 0 || n != atoi(argv[2])) { printf("FAIL: %d cases ran, %s expected\n", n, argv[2]); bad = 1; }
	printf("%s: %d cases\n", bad ? "FAIL" : "ok", n);
	return bad;
}
