/* SPDX-License-Identifier: GPL-3.0-only */
/* A small real program: counts lines, words and bytes of a file, sorts its lines (numerically when WCSORT_NUMERIC is set) and
 * sums the numbers it finds. One source for two builds: the private libSystem with its own headers, and the host's (D0 reference). */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int cmp_text(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int cmp_num(const void *a, const void *b)
{
	long x = strtol(*(char *const *)a, 0, 10), y = strtol(*(char *const *)b, 0, 10);
	return x < y ? -1 : x > y ? 1 : cmp_text(a, b);
}

int main(int argc, char **argv)
{
	if (argc != 2) { fprintf(stderr, "usage: wcsort FILE\n"); return 2; }
	int numeric = getenv("WCSORT_NUMERIC") != NULL;
	int fd = open(argv[1], O_RDONLY);
	if (fd < 0) { fprintf(stderr, "wcsort: %s: %s (errno %d)\n", argv[1], strerror(errno), errno); return 1; }
	size_t cap = 16, len = 0;
	char *buf = malloc(cap);
	for (;;) {
		if (len + 1 > cap / 2) { cap *= 2; buf = realloc(buf, cap); }
		ssize_t n = read(fd, buf + len, cap - len - 1);
		if (n < 0) { perror("read"); return 1; }
		if (n == 0) break;
		len += (size_t)n;
	}
	close(fd);
	buf[len] = 0;
	size_t nlines = 0, words = 0, lcap = 4;
	char **lines = malloc(lcap * sizeof *lines);
	int inword = 0;
	char *start = buf;
	for (size_t i = 0; i <= len; i++) {
		int c = (unsigned char)buf[i];
		if (i < len && !isspace(c)) { if (!inword) words++; inword = 1; } else inword = 0;
		if (i == len ? start < buf + len : c == '\n') {
			buf[i] = 0;
			if (nlines == lcap) { lcap *= 2; lines = realloc(lines, lcap * sizeof *lines); }
			lines[nlines++] = start;
			start = buf + i + 1;
		}
	}
	qsort(lines, nlines, sizeof *lines, numeric ? cmp_num : cmp_text);
	long long sum = 0;
	int overflow = 0;
	for (size_t i = 0; i < nlines; i++) {
		char *end;
		errno = 0;
		long v = strtol(lines[i], &end, 10);
		if (errno == ERANGE) overflow++;
		else if (end != lines[i]) sum += v;
		printf("%3zu: %s\n", i + 1, lines[i]);
	}
	char key[] = "20";
	char *k = key;
	char **hit = bsearch(&k, lines, nlines, sizeof *lines, cmp_text);
	printf("%zu lines, %zu words, %zu bytes; sum %lld; %d out of range; \"20\" %s\n", nlines, words, len, sum, overflow, hit ? "found" : "absent");
	fprintf(stderr, "%s: done (%s)\n", "wcsort", getenv("WCSORT_NOTE") ? getenv("WCSORT_NOTE") : "no note");
	free(lines);
	free(buf);
	return nlines > 0 ? 0 : 3;
}
