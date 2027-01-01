/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: the C library under four threads. Modes: malloc (pattern-checked blocks), resize (calloc and realloc), files (fopen, fclose, fflush(0)), printf (lines to a pipe), errno (one value per thread), putc (putc and printf on one stream). */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { THREADS = 4 };
static volatile int ready;
static void start_together(void)
{
	__atomic_add_fetch(&ready, 1, __ATOMIC_SEQ_CST);
	while (ready < THREADS) {}
}

static void *malloc_worker(void *a)
{
	long id = (long)a, bad = 0;
	unsigned char *live[64] = { 0 };
	start_together();
	for (int i = 0; i < 100000; i++) {
		int k = i % 64;
		size_t n = 16 + (size_t)((i * 7 + id) % 200);
		if (live[k]) {
			for (size_t j = 0; j < 16; j++) if (live[k][j] != (unsigned char)(id + 1)) bad++;
			free(live[k]);
		}
		live[k] = malloc(n);
		if (!live[k]) { bad++; continue; }
		memset(live[k], (int)(id + 1), n);
	}
	for (int k = 0; k < 64; k++) free(live[k]);
	return (void *)bad;
}

static void *printf_worker(void *a)
{
	start_together();
	for (int i = 0; i < 1000; i++) printf("T%ld line %d ................................\n", (long)a, i);
	return 0;
}

static void *putc_worker(void *a) /* odd threads putc a character, even ones print whole lines: putc must wait for the stream lock a printf holds */
{
	start_together();
	for (int i = 0; i < 1000; i++) {
		if ((long)a & 1) putc('x', stdout);
		else printf("T%ld line %d ................................\n", (long)a, i);
	}
	return 0;
}

static void *resize_worker(void *a) /* calloc hands out zeroed reused blocks, realloc keeps the bytes */
{
	long id = (long)a, bad = 0;
	unsigned char *live[64] = { 0 };
	size_t len[64] = { 0 };
	start_together();
	for (int i = 0; i < 100000; i++) {
		int k = i % 64;
		size_t n = 1 + (size_t)((i * 13 + id) % 700);
		if (!live[k]) {
			live[k] = calloc(n, 1);
			if (!live[k]) { bad++; continue; }
			for (size_t j = 0; j < n; j++) if (live[k][j]) { bad++; break; }
		} else if (i % 3) {
			unsigned char *q = realloc(live[k], n);
			if (!q) { bad++; continue; }
			live[k] = q;
			for (size_t j = 0; j < (n < len[k] ? n : len[k]); j++) if (q[j] != (unsigned char)(id + 1)) { bad++; break; }
		} else {
			free(live[k]);
			live[k] = 0;
			continue;
		}
		memset(live[k], (int)(id + 1), n);
		len[k] = n;
	}
	for (int k = 0; k < 64; k++) free(live[k]);
	return (void *)bad;
}

static void *file_worker(void *a) /* every fopen and fclose edits the list of open streams that fflush(0) walks */
{
	long id = (long)a, bad = 0;
	char path[64], line[64], want[64];
	start_together();
	for (int i = 0; i < 300; i++) {
		FILE *f[4];
		for (int k = 0; k < 4; k++) {
			snprintf(path, sizeof path, "t%ld.%d", id, k); /* in the work folder: --root moves only what dyld loads */
			f[k] = fopen(path, "w");
			if (!f[k] || fprintf(f[k], "%ld %d %d\n", id, i, k) < 0) bad++;
		}
		if (i % 16 == 0 && fflush(0)) bad++;
		for (int k = 0; k < 4; k++) if (f[k] && fclose(f[k])) bad++;
		for (int k = 0; k < 4; k++) {
			snprintf(path, sizeof path, "t%ld.%d", id, k); /* in the work folder: --root moves only what dyld loads */
			snprintf(want, sizeof want, "%ld %d %d\n", id, i, k);
			FILE *r = fopen(path, "r");
			if (!r || !fgets(line, sizeof line, r) || strcmp(line, want)) bad++;
			if (r) fclose(r);
		}
	}
	return (void *)bad;
}

static void *errno_worker(void *a)
{
	long id = (long)a, bad = 0;
	start_together();
	for (int i = 0; i < 20000; i++) {
		errno = (int)(id + 1);
		if (i % 7 == 0) free(malloc(64));
		if (errno != (int)(id + 1)) bad++;
	}
	return (void *)bad;
}

int main(int argc, char **argv)
{
	void *(*fn)(void *) = argc > 1 && !strcmp(argv[1], "putc") ? putc_worker : argc > 1 && !strcmp(argv[1], "printf") ? printf_worker : argc > 1 && !strcmp(argv[1], "errno") ? errno_worker : argc > 1 && !strcmp(argv[1], "resize") ? resize_worker : argc > 1 && !strcmp(argv[1], "files") ? file_worker : malloc_worker;
	pthread_t t[THREADS];
	long bad = 0;
	errno = 77;
	for (long i = 0; i < THREADS; i++) pthread_create(&t[i], 0, fn, (void *)i);
	for (int i = 0; i < THREADS; i++) { void *r; pthread_join(t[i], &r); bad += (long)r; }
	if (fn == printf_worker || fn == putc_worker) return 0;
	printf("%s: %ld bad, main errno %d\n", argc > 1 ? argv[1] : "malloc", bad, errno);
	return bad || errno != 77;
}
