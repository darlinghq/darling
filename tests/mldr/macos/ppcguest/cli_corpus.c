/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 multi-utility POSIX CLI corpus run on both native arm64 and ppc32/Dolphin for D0 comparison.
 * Modes:
 *   corpus WORKDIR   - getopt, wc/getline, sort/strdup/qsort, grep/strstr/strtok_r,
 *                      sscanf/vsscanf/vfscanf/scanf (stdin), recursive ls (cli_corpus_fs.c),
 *                      expression evaluator + CRC32 + RLE round-trip
 *   gdir WORKDIR     - direct getdirentries64 (344) BE dirent + basep multi-call + error-path checks
 *   gdir_guards DIR  - PPC-only stdio/shares_stdio + window-top wrap checks */
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern void walk_dir(const char *root, const char *rel, int depth, int *bad_checks);
extern int run_gdir(const char *many_dir);
extern int run_gdir_guards(const char *many_dir);

#if defined(__ppc__) || defined(__powerpc__)
extern int *__error(void);
#define IMP(name) static __typeof__(name) *volatile name##_imp = name
IMP(realloc); IMP(free);
IMP(printf); IMP(snprintf); IMP(fopen); IMP(fclose); IMP(getline);
IMP(scanf); IMP(sscanf); IMP(vfscanf); IMP(vsscanf);
IMP(qsort); IMP(strcmp); IMP(strcasecmp); IMP(strlen); IMP(strdup);
IMP(strstr); IMP(strtok_r); IMP(memcmp);
IMP(getopt); IMP(isdigit); IMP(__error);

#define realloc realloc_imp
#define free free_imp
#define printf printf_imp
#define snprintf snprintf_imp
#define fopen fopen_imp
#define fclose fclose_imp
#define getline getline_imp
#define scanf scanf_imp
#define sscanf sscanf_imp
#define vfscanf vfscanf_imp
#define vsscanf vsscanf_imp
#define qsort qsort_imp
#define strcmp strcmp_imp
#define strcasecmp strcasecmp_imp
#define strlen strlen_imp
#define strdup strdup_imp
#define strstr strstr_imp
#define strtok_r strtok_r_imp
#define memcmp memcmp_imp
#define getopt getopt_imp
#define isdigit isdigit_imp
#define __error __error_imp
#define ERRNO (*__error())
#else
#define ERRNO errno
#endif

static int call_vsscanf(const char *s, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vsscanf(s, fmt, ap);
	va_end(ap);
	return r;
}

static int call_vfscanf(FILE *f, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vfscanf(f, fmt, ap);
	va_end(ap);
	return r;
}

int cmp_cstr(const void *a, const void *b)
{
	const char *sa = *(const char *const *)a;
	const char *sb = *(const char *const *)b;
	return strcmp(sa, sb);
}

static int cmp_cstr_ci(const void *a, const void *b)
{
	const char *sa = *(const char *const *)a;
	const char *sb = *(const char *const *)b;
	int r = strcasecmp(sa, sb);
	return r ? r : strcmp(sa, sb);
}

/* ---- 1. getopt ---- */
static void run_getopt_suite(void)
{
	char *av1[9];
	av1[0] = "cli"; av1[1] = "-ab"; av1[2] = "-o"; av1[3] = "alpha";
	av1[4] = "-obeta"; av1[5] = "--"; av1[6] = "-notopt"; av1[7] = "pos"; av1[8] = NULL;
	int ac1 = 8;
	opterr = 0;
	optind = 1;
	optreset = 1;
	printf("getopt1=");
	int c;
	while ((c = getopt(ac1, av1, "abo:z")) != -1) {
		printf("%c:%s:%d;", c, optarg ? optarg : "-", optopt);
	}
	printf("idx=%d,rem=%s,%s\n", optind, av1[optind], av1[optind + 1]);

	char *av2[4];
	av2[0] = "cli"; av2[1] = "-x"; av2[2] = "-o"; av2[3] = NULL;
	int ac2 = 3;
	opterr = 0;
	optind = 1;
	optreset = 1;
	int r_ill = getopt(ac2, av2, ":ao:");
	int oo_ill = optopt;
	char *oa_ill = optarg;
	int r_miss = getopt(ac2, av2, ":ao:");
	int oo_miss = optopt;
	int r_end = getopt(ac2, av2, ":ao:");
	printf("getopt2=%c/%c/%d,%c/%c,%d\n",
		r_ill, oo_ill, oa_ill == NULL, r_miss, oo_miss, r_end);

	/* optreset clears bundle position without resetting optind (Darwin semantics). */
	char *av3[4];
	av3[0] = "cli"; av3[1] = "-ab"; av3[2] = "-c"; av3[3] = NULL;
	int ac3 = 3;
	opterr = 0;
	optind = 1;
	optreset = 1;
	int g1 = getopt(ac3, av3, "abc");
	optreset = 1;
	int g2 = getopt(ac3, av3, "abc");
	printf("getopt3=%c,%c,ind=%d\n", g1, g2, optind);

	/* Non-argument option after an argument option must clear optarg on Darwin. */
	char *av4[5];
	av4[0] = "cli"; av4[1] = "-o"; av4[2] = "val"; av4[3] = "-a"; av4[4] = NULL;
	opterr = 0;
	optind = 1;
	optreset = 1;
	int g4a = getopt(4, av4, "ao:");
	int oa4a = optarg != NULL;
	int g4b = getopt(4, av4, "ao:");
	int oa4b = optarg == NULL;
	printf("getopt4=%c/%d,%c/%d\n", g4a, oa4a, g4b, oa4b);
}

/* ---- 2. wc + sort + grep (getline / strdup / qsort / strstr / strtok_r) ---- */
static void run_text_utils(const char *path)
{
	FILE *fp = fopen(path, "r");
	if (!fp) { printf("text_fopen_err=%d\n", ERRNO); return; }
	char *line = NULL;
	size_t cap = 0;
	long nread;
	size_t lines = 0, words = 0, bytes = 0, maxlen = 0;
	char **arr = NULL;
	size_t narr = 0, carr = 0;
	int grep_hits = 0;
	printf("grep=");
	while ((nread = getline(&line, &cap, fp)) != -1) {
		bytes += (size_t)nread;
		if (nread > 0 && line[nread - 1] == '\n') lines++;
		size_t llen = (size_t)nread;
		if (llen > maxlen) maxlen = llen;
		int in_w = 0;
		for (size_t i = 0; i < llen; i++) {
			unsigned char ch = (unsigned char)line[i];
			if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
				in_w = 0;
			} else if (!in_w) {
				in_w = 1;
				words++;
			}
		}
		if (nread > 0 && line[nread - 1] == '\n') line[nread - 1] = '\0';
		if (narr == carr) {
			carr = carr ? carr * 2 : 16;
			arr = realloc(arr, carr * sizeof *arr);
		}
		arr[narr++] = strdup(line);
		if (strstr(line, "ERR")) {
			char *copy = strdup(line);
			char *save = NULL;
			int nf = 0;
			char *tok = strtok_r(copy, " \t:", &save);
			char *last = "";
			while (tok) { nf++; last = tok; tok = strtok_r(NULL, " \t:", &save); }
			printf("%zu:%d:%s|", narr, nf, last);
			free(copy);
			grep_hits++;
		}
	}
	printf("hits=%d\n", grep_hits);
	free(line);
	fclose(fp);
	printf("wc=l:%zu,w:%zu,b:%zu,max:%zu,total_lines:%zu\n", lines, words, bytes, maxlen, narr);

	qsort(arr, narr, sizeof *arr, cmp_cstr);
	printf("sort_first=%s sort_last_len=%zu\n",
		narr ? arr[0] : "", narr ? strlen(arr[narr - 1]) : 0);
	qsort(arr, narr, sizeof *arr, cmp_cstr_ci);
	printf("sort_ci=");
	for (size_t i = 0; i < narr && i < 4; i++) {
		printf("%s%s", i ? "|" : "", arr[i]);
	}
	printf("\n");
	for (size_t i = 0; i < narr; i++) free(arr[i]);
	free(arr);
}

/* ---- 3. scanf / sscanf / vsscanf / vfscanf ---- */
static void run_scanf_suite(const char *scan_path)
{
	int a = 0;
	unsigned int u = 0;
	unsigned long long hx = 0;
	double d = 0.0;
	char word[32] = { 0 }, set[32] = { 0 }, ch = 0;
	int consumed = 0;
	int m1 = sscanf("  -42 3000000000 0x123456789ab 6.25 skip hello abc123!Z",
		"%d %u %llx %lf %*s %3s%*s %[a-z0-9]!%c",
		&a, &u, &hx, &d, word, set, &ch);
	int a2 = 0, n_val = 0;
	char set2[32] = { 0 };
	int m2 = call_vsscanf("item=77,tag=ok", "item=%d,tag=%n%2s", &a2, &consumed, set2);
	int m_eof = sscanf("   ", "%d", &n_val);
	int m_fail = sscanf("xyz", "%d", &n_val);
	printf("sscanf=%d,%d,%u,%llx,%.2f,%s,%s,%c|vs=%d,%d,%d,%s|eof=%d,fail=%d\n",
		m1, a, u, hx, d, word, set, ch, m2, a2, consumed, set2, m_eof, m_fail);

	FILE *sf = fopen(scan_path, "r");
	if (!sf) { printf("vfscanf_fopen_err=%d\n", ERRNO); return; }
	int f1 = 0, f2 = 0;
	char fs[32] = { 0 };
	double fd = 0.0;
	int mf = call_vfscanf(sf, "%31s %d %d %lf", fs, &f1, &f2, &fd);
	fclose(sf);
	printf("vfscanf=%d,%s,%d,%d,%.3f\n", mf, fs, f1, f2, fd);

	int si = 0;
	char ss[32] = { 0 };
	double sd = 0.0;
	int ms = scanf("%31s %d %lf", ss, &si, &sd);
	printf("scanf=%d,%s,%d,%.2f\n", ms, ss, si, sd);
}

/* ---- 4. Expression evaluator + CRC32 + RLE round-trip ---- */
static const char *g_ep;
static long parse_expr(void);
static long parse_factor(void)
{
	while (*g_ep == ' ') g_ep++;
	if (*g_ep == '-') { g_ep++; return -parse_factor(); }
	if (*g_ep == '(') {
		g_ep++;
		long v = parse_expr();
		if (*g_ep == ')') g_ep++;
		return v;
	}
	long v = 0;
	while (isdigit((unsigned char)*g_ep)) { v = v * 10 + (*g_ep - '0'); g_ep++; }
	return v;
}
static long parse_term(void)
{
	long v = parse_factor();
	for (;;) {
		while (*g_ep == ' ') g_ep++;
		if (*g_ep == '*') { g_ep++; v *= parse_factor(); }
		else if (*g_ep == '/') { g_ep++; long d = parse_factor(); v = d ? v / d : 0; }
		else break;
	}
	return v;
}
static long parse_expr(void)
{
	long v = parse_term();
	for (;;) {
		while (*g_ep == ' ') g_ep++;
		if (*g_ep == '+') { g_ep++; v += parse_term(); }
		else if (*g_ep == '-') { g_ep++; v -= parse_term(); }
		else break;
	}
	return v;
}

static uint32_t crc32_ieee(const unsigned char *buf, size_t len)
{
	uint32_t crc = 0xffffffffu;
	for (size_t i = 0; i < len; i++) {
		crc ^= buf[i];
		for (int b = 0; b < 8; b++)
			crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
	}
	return ~crc;
}

static void run_workload(void)
{
	static const char *const exprs[] = {
		"1 + 2 * 3 - 4",
		"(10 + 20) * (3 + 4) / 7",
		"-5 * (8 - 13) + 100 / 4",
		"((7 + 3) * (9 - 2) + 5) * 3",
		"1000 - 3 * (45 + 55) + 12 / 3"
	};
	printf("expr=");
	for (size_t i = 0; i < sizeof exprs / sizeof exprs[0]; i++) {
		g_ep = exprs[i];
		printf("%s%ld", i ? "," : "", parse_expr());
	}
	printf("\n");

	unsigned char src[1024];
	size_t pos = 0;
	for (unsigned int k = 0; pos < sizeof src; k++) {
		unsigned char byte = (unsigned char)((k * 37u + 13u) & 0x7fu);
		size_t run = (k % 5u) + 1u;
		while (run-- && pos < sizeof src) src[pos++] = byte;
	}
	unsigned char enc[2048], dec[1024];
	size_t elen = 0, i = 0;
	while (i < sizeof src) {
		unsigned char v = src[i];
		size_t run = 1;
		while (i + run < sizeof src && src[i + run] == v && run < 255) run++;
		enc[elen++] = (unsigned char)run;
		enc[elen++] = v;
		i += run;
	}
	size_t dlen = 0;
	for (i = 0; i + 1 < elen; i += 2) {
		size_t run = enc[i];
		unsigned char v = enc[i + 1];
		while (run-- && dlen < sizeof dec) dec[dlen++] = v;
	}
	int rt_ok = (dlen == sizeof src && memcmp(src, dec, sizeof src) == 0);
	printf("crc32=%08x rle=%zu/%zu/ok=%d\n",
		crc32_ieee(src, sizeof src), elen, dlen, rt_ok);
}

static int run_corpus(const char *workdir)
{
	char text_path[1024], scan_path[1024], tree_path[1024];
	snprintf(text_path, sizeof text_path, "%s/sample.txt", workdir);
	snprintf(scan_path, sizeof scan_path, "%s/scan.txt", workdir);
	snprintf(tree_path, sizeof tree_path, "%s/tree", workdir);
	run_getopt_suite();
	run_text_utils(text_path);
	run_scanf_suite(scan_path);
	int bad_checks = 0;
	walk_dir(tree_path, "", 0, &bad_checks);
	printf("ls_bad_checks=%d\n", bad_checks);
	run_workload();
	return bad_checks ? 1 : 0;
}

int main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "corpus") == 0) return run_corpus(argv[2]);
	if (argc == 3 && strcmp(argv[1], "gdir") == 0) return run_gdir(argv[2]);
	if (argc == 3 && strcmp(argv[1], "gdir_guards") == 0) return run_gdir_guards(argv[2]);
	return 2;
}
