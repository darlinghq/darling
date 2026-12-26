/* SPDX-License-Identifier: GPL-3.0-only */
/* Strings, number parsing, ctype, sorting, setjmp, atexit, FILE I/O, program variables: each line printed is diffed against the host's libc.
 * Usage: libc_misc SCRATCH_DIR ARGS... */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char ***_NSGetEnviron(void);
extern char ***_NSGetArgv(void);
extern int *_NSGetArgc(void);

static void at_a(void) { printf("atexit a\n"); }
static void at_b(void) { printf("atexit b\n"); }
static int cmp_int(const void *a, const void *b) { int x = *(const int *)a, y = *(const int *)b; return (x > y) - (x < y); }
static int cmp_rev(const void *a, const void *b) { return cmp_int(b, a); }
static jmp_buf jb;
static __attribute__((noinline)) void jump(int depth, int val) { if (depth == 0) longjmp(jb, val); jump(depth - 1, val); __asm__ volatile(""); } /* real frames at -O2: no tail call */

static void strtol_case(const char *s, int base)
{
	char *end;
	errno = 0;
	long v = strtol(s, &end, base);
	int e1 = errno;
	errno = 0;
	unsigned long u = strtoul(s, &end, base);
	printf("strtol(\"%s\", %d) = %ld, end %ld, errno %d | strtoul = %lu, errno %d\n", s, base, v, (long)(end - s), e1, u, errno);
}

/* sj_regs(buf): sets x19-x28, the frame pointer and d8-d15 to known values, setjmp, clobbers them all, longjmp, and returns how many differ after the jump */
__asm__(
".text\n.globl _sj_regs\n.p2align 2\n_sj_regs:\n"
"	stp x29, x30, [sp, #-176]!\n	mov x29, sp\n"
"	stp x19, x20, [sp, #16]\n	stp x21, x22, [sp, #32]\n	stp x23, x24, [sp, #48]\n	stp x25, x26, [sp, #64]\n	stp x27, x28, [sp, #80]\n"
"	stp d8, d9, [sp, #96]\n	stp d10, d11, [sp, #112]\n	stp d12, d13, [sp, #128]\n	stp d14, d15, [sp, #144]\n	str x0, [sp, #160]\n"
"	mov x19, #101\n	mov x20, #102\n	mov x21, #103\n	mov x22, #104\n	mov x23, #105\n	mov x24, #106\n	mov x25, #107\n	mov x26, #108\n	mov x27, #109\n	mov x28, #110\n"
"	mov x9, #201\n	scvtf d8, x9\n	mov x9, #202\n	scvtf d9, x9\n	mov x9, #203\n	scvtf d10, x9\n	mov x9, #204\n	scvtf d11, x9\n"
"	mov x9, #205\n	scvtf d12, x9\n	mov x9, #206\n	scvtf d13, x9\n	mov x9, #207\n	scvtf d14, x9\n	mov x9, #208\n	scvtf d15, x9\n"
"	ldr x0, [sp, #160]\n	bl _setjmp\n	cbnz w0, 2f\n"
"	mov x29, #0\n	mov x19, #0\n	mov x20, #0\n	mov x21, #0\n	mov x22, #0\n	mov x23, #0\n	mov x24, #0\n	mov x25, #0\n	mov x26, #0\n	mov x27, #0\n	mov x28, #0\n"
"	fmov d8, xzr\n	fmov d9, xzr\n	fmov d10, xzr\n	fmov d11, xzr\n	fmov d12, xzr\n	fmov d13, xzr\n	fmov d14, xzr\n	fmov d15, xzr\n"
"	ldr x0, [sp, #160]\n	mov w1, #1\n	bl _longjmp\n"
"2:	mov x0, #0\n	mov x9, sp\n	cmp x29, x9\n	cinc x0, x0, ne\n"
"	cmp x19, #101\n	cinc x0, x0, ne\n	cmp x20, #102\n	cinc x0, x0, ne\n	cmp x21, #103\n	cinc x0, x0, ne\n	cmp x22, #104\n	cinc x0, x0, ne\n"
"	cmp x23, #105\n	cinc x0, x0, ne\n	cmp x24, #106\n	cinc x0, x0, ne\n	cmp x25, #107\n	cinc x0, x0, ne\n	cmp x26, #108\n	cinc x0, x0, ne\n"
"	cmp x27, #109\n	cinc x0, x0, ne\n	cmp x28, #110\n	cinc x0, x0, ne\n"
"	mov x9, #201\n	scvtf d16, x9\n	fcmp d8, d16\n	cinc x0, x0, ne\n	mov x9, #202\n	scvtf d16, x9\n	fcmp d9, d16\n	cinc x0, x0, ne\n"
"	mov x9, #203\n	scvtf d16, x9\n	fcmp d10, d16\n	cinc x0, x0, ne\n	mov x9, #204\n	scvtf d16, x9\n	fcmp d11, d16\n	cinc x0, x0, ne\n"
"	mov x9, #205\n	scvtf d16, x9\n	fcmp d12, d16\n	cinc x0, x0, ne\n	mov x9, #206\n	scvtf d16, x9\n	fcmp d13, d16\n	cinc x0, x0, ne\n"
"	mov x9, #207\n	scvtf d16, x9\n	fcmp d14, d16\n	cinc x0, x0, ne\n	mov x9, #208\n	scvtf d16, x9\n	fcmp d15, d16\n	cinc x0, x0, ne\n"
"	ldp x19, x20, [sp, #16]\n	ldp x21, x22, [sp, #32]\n	ldp x23, x24, [sp, #48]\n	ldp x25, x26, [sp, #64]\n	ldp x27, x28, [sp, #80]\n"
"	ldp d8, d9, [sp, #96]\n	ldp d10, d11, [sp, #112]\n	ldp d12, d13, [sp, #128]\n	ldp d14, d15, [sp, #144]\n"
"	ldp x29, x30, [sp], #176\n	ret\n");
extern int sj_regs(jmp_buf);

int main(int argc, char **argv)
{
	printf("errno at main: %d\n", errno);
	/* program variables */
	printf("argc %d, _NSGetArgc %d, argv same %d, progname ok %d\n", argc, *_NSGetArgc(), *_NSGetArgv() == argv, strstr(argv[0], "libc_misc") != NULL);
	for (int i = 1; i < argc; i++) printf("arg %d [%s]\n", i, argv[i]);
	printf("getenv LIBC_T=[%s] missing=%p empty=[%s] prefix=%p\n", getenv("LIBC_T"), (void *)getenv("LIBC_NOT_SET"), getenv("LIBC_E"), (void *)getenv("LIBC_"));
	{ char **e = *_NSGetEnviron(); int seen = 0; for (; *e; e++) if (!strncmp(*e, "LIBC_T=", 7)) seen++; printf("environ lists LIBC_T %d time(s)\n", seen); }
	/* string functions */
	char b[64];
	printf("%zu %zu %d %d %d\n", strlen(""), strlen("hello"), strcmp("a", "b") < 0, strcmp("b", "a") > 0, strcmp("same", "same"));
	printf("%d %d %d\n", strncmp("abcX", "abcY", 3), strncmp("abcX", "abcY", 4) < 0, strncmp("a", "b", 0));
	strcpy(b, "hello"); strcat(b, ", world"); strncat(b, "!!!!", 2);
	printf("[%s] %zu\n", b, strlen(b));
	memset(b, 'x', 8); b[8] = 0; strncpy(b, "ab", 5);
	printf("strncpy pads: %d %d %d %d [%s]\n", b[2], b[3], b[4], b[5], b + 5);
	printf("[%s] [%s] [%s] %d\n", strchr("hello", 'l'), strrchr("hello", 'l'), strstr("hello world", "o w"), strchr("hello", 'z') == NULL);
	printf("%d %d\n", strstr("hello", "") != NULL, strstr("hello", "hellooo") == NULL);
	printf("strchr NUL %d, strspn %zu, strcspn %zu, strpbrk [%s]\n", *strchr("abc", 0) == 0, strspn("aabbcc", "ab"), strcspn("aabbcc", "c"), strpbrk("hello", "xol"));
	char *d = strdup("duplicate"); printf("[%s] %d\n", d, d != NULL); free(d);
	d = strndup("truncate me", 8); printf("[%s]\n", d); free(d);
	char tok[] = "a,b;;c d"; printf("tok:"); for (char *t = strtok(tok, ",; "); t; t = strtok(NULL, ",; ")) printf(" [%s]", t); printf("\n");
	printf("%d %d %d\n", strcasecmp("HeLLo", "hello"), strncasecmp("HELP", "hello", 3), strcasecmp("a", "B") < 0);
	char m[16] = "0123456789abcde"; memmove(m + 2, m, 8); m[15] = 0; printf("memmove [%s]\n", m);
	memcpy(m, "ABCD", 4); printf("memcpy [%s] memcmp %d %d memchr [%s]\n", m, memcmp("abc", "abd", 3) < 0, memcmp("abc", "abc", 3), (char *)memchr("hello", 'l', 5));
	size_t mismatch = 0; { unsigned char x[300], y[300]; for (int i = 0; i < 300; i++) x[i] = y[i] = (unsigned char)(i * 7); y[257] ^= 1; for (size_t i = 0; i < 300; i++) if (x[i] != y[i]) { mismatch = i; break; } printf("memcmp finds %d at %zu\n", memcmp(x, y, 300) < 0, mismatch); }
	for (size_t off = 0; off < 17; off++) { char src[64], dst[64]; memset(src, 'q', sizeof src); memcpy(dst + off, src, 33); printf("%d", dst[off + 32] == 'q'); } printf("\n");
	/* numbers */
	strtol_case("  42abc", 10); strtol_case("-17", 10); strtol_case("0x1F", 0); strtol_case("0x1F", 16); strtol_case("017", 0); strtol_case("017", 10);
	strtol_case("zz", 36); strtol_case("", 10); strtol_case("   ", 10); strtol_case("+5", 10); strtol_case("12", 1); strtol_case("9223372036854775807", 10);
	strtol_case("9223372036854775808", 10); strtol_case("-9223372036854775808", 10); strtol_case("-9223372036854775809", 10);
	strtol_case("18446744073709551615", 10); strtol_case("18446744073709551616", 10); strtol_case("-1", 10); strtol_case("0b101", 0); strtol_case("1_000", 10);
	{ char *end; printf("strtoll %lld, strtoull %llu, atoi %d %d %d, atol %ld, atoll %lld\n", strtoll("-5000000000", &end, 10), strtoull("5000000000", &end, 10), atoi("12x"), atoi("-7"), atoi("x"), atol("123456789012"), atoll("-9")); }
	{ char *end; printf("strtod %g %g %g %g end %ld; atof %g\n", strtod("3.25", &end), strtod("-1e3", NULL), strtod("0x1p4", NULL), strtod("1e999", NULL), (long)(end - "3.25"), atof("2.5xyz")); }
	printf("abs %d %d, labs %ld, llabs %lld, div %d %d, ldiv %ld %ld\n", abs(-5), abs(5), labs(-6L), llabs(-7LL), div(7, 2).quot, div(-7, 2).rem, ldiv(-9L, 4L).quot, ldiv(-9L, 4L).rem);
	/* sorting and searching */
	{ int v[200]; unsigned s = 12345; for (int i = 0; i < 200; i++) { s = s * 1103515245u + 12345u; v[i] = (int)(s >> 16) % 1000; }
	  qsort(v, 200, sizeof v[0], cmp_int); int ok = 1; for (int i = 1; i < 200; i++) if (v[i - 1] > v[i]) ok = 0;
	  int *f = bsearch(&v[77], v, 200, sizeof v[0], cmp_int); int key = 100000; int *nf = bsearch(&key, v, 200, sizeof v[0], cmp_int);
	  printf("qsort ordered %d, first %d last %d, bsearch %d miss %d\n", ok, v[0], v[199], f != NULL && *f == v[77], nf == NULL);
	  qsort(v, 200, sizeof v[0], cmp_rev); printf("reverse first %d last %d\n", v[0], v[199]);
	  qsort(v, 0, sizeof v[0], cmp_int); qsort(v, 1, sizeof v[0], cmp_int); }
	/* ctype over the whole byte range, plus EOF */
	{ unsigned h = 0;
	  for (int c = -1; c < 256; c++) {
		unsigned each = (unsigned)(!!isalnum(c)) | (unsigned)(!!isalpha(c)) << 1 | (unsigned)(!!isblank(c)) << 2 | (unsigned)(!!iscntrl(c)) << 3 |
			(unsigned)(!!isdigit(c)) << 4 | (unsigned)(!!isgraph(c)) << 5 | (unsigned)(!!islower(c)) << 6 | (unsigned)(!!isprint(c)) << 7 |
			(unsigned)(!!ispunct(c)) << 8 | (unsigned)(!!isspace(c)) << 9 | (unsigned)(!!isupper(c)) << 10 | (unsigned)(!!isxdigit(c)) << 11;
		h = (h * 31 + each) * 31 + (unsigned)(tolower(c) & 0xff) + (unsigned)(toupper(c) & 0xff) * 3;
	  }
	  printf("ctype hash %u\n", h); }
	/* setjmp and longjmp */
	{ volatile int n = 0; int r = setjmp(jb); if (r == 0) { n++; jump(5, 7); printf("not reached\n"); } printf("longjmp returned %d after %d pass(es)\n", r, n); r = setjmp(jb); if (r == 0) jump(0, 0); printf("longjmp(0) returned %d\n", r); }
	{ jmp_buf rb; printf("callee-saved registers differing after longjmp: %d\n", sj_regs(rb)); }
	/* the table texts are our own wording (strerr_probe checks them); here only the shape: non-empty in range, the unknown format outside */
	for (int e = 0; e <= 110; e++) { const char *m = strerror(e); printf("strerror %d: %s\n", e, e < 108 ? (*m ? "text" : "EMPTY") : m); }
	/* FILE I/O through a scratch file */
	if (argc > 1) {
		char path[512]; snprintf(path, sizeof path, "%s/libc_misc.txt", argv[1]);
		FILE *f = fopen(path, "w"); if (!f) { printf("fopen w failed %d\n", errno); return 1; }
		fprintf(f, "line one\nline two %d\n", 2); fputs("no newline at the end", f); fputc('!', f); fwrite("<bin>", 1, 5, f);
		printf("fclose %d\n", fclose(f));
		f = fopen(path, "r"); char line[40]; int n = 0;
		while (fgets(line, sizeof line, f)) { size_t l = strlen(line); printf("fgets %d [%s]%s\n", ++n, line, l && line[l - 1] == '\n' ? " nl" : ""); }
		printf("feof %d ferror %d\n", feof(f) != 0, ferror(f));
		rewind(f); printf("getc %c ungetc %d getc %c ftell %ld\n", getc(f), ungetc('Z', f), getc(f), ftell(f));
		fseek(f, -6, SEEK_END); { char t[8] = {0}; size_t r = fread(t, 1, 7, f); printf("fread %zu [%s] eof %d\n", r, t, feof(f) != 0); }
		fseek(f, 5, SEEK_SET); { char t[5] = {0}; fread(t, 1, 3, f); printf("after fseek [%s] ftell %ld\n", t, ftell(f)); }
		fclose(f);
		f = fopen(path, "w"); fputs("short", f); fclose(f); /* an existing, longer file must be truncated */
		f = fopen(path, "r"); { char t[64] = {0}; size_t r = fread(t, 1, 63, f); printf("fopen w truncated: [%s] %zu\n", t, r); } fclose(f);
		f = fopen(path, "w"); fprintf(f, "line one\nline two %d\n", 2); fputs("no newline at the end", f); fclose(f);
		errno = 0; f = fdopen(99, "r"); printf("fdopen(99): %p errno %d\n", (void *)f, errno);
		f = fopen(path, "a"); fputs("\nappended\n", f); fclose(f);
		f = fopen(path, "r"); { char *lp = NULL, last[32] = ""; size_t cap = 0; long r; int cnt = 0; while ((r = getline(&lp, &cap, f)) >= 0) { cnt++; strncpy(last, lp, sizeof last - 1); } printf("getline counted %d lines, last [%s]\n", cnt, last); free(lp); } fclose(f);
		errno = 0; f = fopen("/nonexistent/dir/file", "r"); printf("fopen missing: %p errno %d\n", (void *)f, errno);
		unlink(path);
		printf("unlinked, reopen %p\n", (void *)fopen(path, "r"));
	}
	printf("isatty(0)=%d isatty(1)=%d (stdio redirected) getpid>0 %d\n", isatty(0), isatty(1), getpid() > 0);
	atexit(at_a); atexit(at_b);
	printf("stdout without newline at exit");
	fprintf(stderr, "stderr is unbuffered\n");
	exit(argc > 2 ? 9 : 0);
}
