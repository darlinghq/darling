/* SPDX-License-Identifier: GPL-3.0-only */
/* gsortcfg: sorts the lines of files or stdin; -r reverses, -n compares leading integers, -s SEED shuffles with rand instead.
 * Corpus program. Usage: gsortcfg [-r] [-n] [-s SEED] [file ...] | -w */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct cfg { int reverse, numeric; };
static struct cfg cfg;

static int cmp(void *thunk, const void *pa, const void *pb)
{
	const struct cfg *k = thunk;
	const char *a = *(char *const *)pa, *b = *(char *const *)pb;
	int r = 0;
	if (k != &cfg) { fputs("gsortcfg: the comparator got the wrong context\n", stderr); exit(3); }
	if (k->numeric) { long x = strtol(a, NULL, 10), y = strtol(b, NULL, 10); r = x < y ? -1 : x > y; }
	if (!r) r = strcmp(a, b); /* a total order: equal lines are identical */
	return k->reverse ? -r : r;
}

/* -w: records wider than the sort's 256 byte buffer */
static int wide_cmp(void *thunk, const void *a, const void *b) { (void)thunk; return memcmp(a, b, 4); }
static int wide(void)
{
	static unsigned char rec[20][700];
	int ok = 1;
	for (int i = 0; i < 20; i++) memset(rec[i], (i * 7) % 20, sizeof rec[i]);
	qsort_r(rec, 20, sizeof rec[0], NULL, wide_cmp);
	for (int i = 0; i < 20; i++)
		for (int k = 0; k < 700; k++) ok &= rec[i][k] == i;
	printf("wide records %s\n", ok ? "sorted" : "damaged");
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "-w")) return wide();
	int c, shuffle = 0;
	unsigned seed = 0;
	char **line = NULL, *buf = NULL;
	size_t n = 0, cap = 0, bufsz = 0;
	while ((c = getopt(argc, argv, "rns:")) != -1) {
		if (c == 'r') cfg.reverse = 1;
		else if (c == 'n') cfg.numeric = 1;
		else if (c == 's') { shuffle = 1; seed = (unsigned)strtoul(optarg, NULL, 10); }
		else { fputs("usage: gsortcfg [-r] [-n] [-s SEED] [file ...]\n", stderr); return 2; }
	}
	for (int i = optind; i < argc || (i == optind && i == argc); i++) {
		FILE *fp = i < argc ? fopen(argv[i], "r") : stdin;
		if (!fp) { perror(argv[i]); return 1; }
		while (getline(&buf, &bufsz, fp) > 0) {
			if (n == cap && !(line = realloc(line, (cap = cap ? cap * 2 : 64) * sizeof *line))) return 1;
			if (!(line[n++] = strdup(buf))) return 1;
		}
		if (fp != stdin) fclose(fp);
	}
	if (shuffle) {
		srand(seed);
		for (size_t i = n; i > 1; i--) { size_t j = (size_t)rand() % i; char *t = line[i - 1]; line[i - 1] = line[j]; line[j] = t; }
	} else qsort_r(line, n, sizeof *line, &cfg, cmp);
	for (size_t i = 0; i < n; i++) fputs(line[i], stdout);
	return 0;
}
