/* SPDX-License-Identifier: GPL-3.0-only */
/* gwc: counts the lines, words, bytes and longest line of files or standard input. Corpus program: built with our
 * headers and libSystem and with the host's, both must behave the same. Usage: gwc [-lwcL] [-t title] [file ...] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int show[4]; /* lines, words, bytes, longest line */
static unsigned long total[4];

static void count(FILE *fp, const char *name)
{
	unsigned long n[4] = { 0, 0, 0, 0 }, cur = 0;
	int c, in_word = 0;
	while ((c = getc(fp)) != EOF) {
		n[2]++;
		if (c == '\n') {
			n[0]++;
			if (cur > n[3]) n[3] = cur;
			cur = 0;
		} else cur++;
		if (c == ' ' || c == '\t' || c == '\n') in_word = 0;
		else if (!in_word) { in_word = 1; n[1]++; }
	}
	if (cur > n[3]) n[3] = cur;
	for (int i = 0; i < 4; i++) {
		if (show[i]) printf("%8lu", n[i]);
		if (i < 3) total[i] += n[i];
		else if (n[3] > total[3]) total[3] = n[3];
	}
	printf("%s%s\n", name ? " " : "", name ? name : "");
}

int main(int argc, char **argv)
{
	int c, bad = 0, any = 0, files;
	const char *title = NULL;
	opterr = 0; /* quiet first pass: it stops at the first bad option, possibly inside a bundle such as -zl */
	while ((c = getopt(argc, argv, ":lwcLt:")) != -1) {
		if (c == 't') { title = optarg; continue; }
		if (c == '?') fprintf(stderr, "gwc: bad option -%c\n", optopt);
		if (c == ':') fprintf(stderr, "gwc: -%c needs a value\n", optopt);
		if (c == '?' || c == ':') { bad = 1; break; }
		show[c == 'l' ? 0 : c == 'w' ? 1 : c == 'c' ? 2 : 3] = any = 1;
	}
	if (bad) { /* rescan from the start so getopt itself prints a message for every bad option */
		opterr = 1; optreset = 1; optind = 1;
		while (getopt(argc, argv, "lwcLt:") != -1) { }
		fprintf(stderr, "usage: gwc [-lwcL] [-t title] [file ...]\n");
		return 2;
	}
	if (!any) show[0] = show[1] = show[2] = 1;
	if (title) printf("== %s\n", title);
	files = argc - optind;
	if (!files) count(stdin, NULL);
	for (int i = optind; i < argc; i++) {
		FILE *fp = fopen(argv[i], "r");
		if (!fp) { perror(argv[i]); continue; }
		count(fp, argv[i]);
		fclose(fp);
	}
	if (files > 1) {
		for (int i = 0; i < 4; i++) if (show[i]) printf("%8lu", total[i]);
		printf(" total\n");
	}
	return 0;
}
