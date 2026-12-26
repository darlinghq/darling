/* SPDX-License-Identifier: GPL-3.0-only */
/* One case matrix for the host probe and the guest: both must print the same bytes. The includer provides <stdio.h>, <stdlib.h>,
 * <string.h>, a __cxa_demangle declaration and the generated corpus[] (cxa_demangle_corpus.py). */
#ifndef CXA_DEMANGLE_CASES_H
#define CXA_DEMANGLE_CASES_H

static void pstr(const char *s)
{
	if (!s) { printf("(null)"); return; }
	putchar('"');
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;
		if (c >= 0x20 && c < 0x7f && c != '"' && c != '\\') putchar(c);
		else printf("\\x%02x", c);
	}
	putchar('"');
}

/* Fresh output buffer each time: status, result and written length. */
static void one(const char *m)
{
	int st = 99;
	size_t len = 777;
	char *r = __cxa_demangle(m, 0, &len, &st);
	printf("%d %lu ", st, (unsigned long)(r ? len : 0));
	pstr(r);
	putchar('\n');
	free(r);
}

static void one_nolen(const char *m)
{
	int st = 99;
	char *r = __cxa_demangle(m, 0, 0, &st);
	printf("nolen %d ", st);
	pstr(r);
	putchar('\n');
	free(r);
}

/* Caller buffer of SIZE bytes holding FILL: result, status, new length, in-place or moved, and whether the buffer was left alone. */
static void buf_case(const char *tag, const char *m, size_t size, size_t *lenp_init, int show_same)
{
	int st = 99;
	char *buf = malloc(size ? size : 1);
	memset(buf, 'Q', size ? size : 1);
	if (size) buf[size - 1] = 0;
	size_t len = lenp_init ? *lenp_init : size;
	char *r = __cxa_demangle(m, buf, &len, &st);
	printf("%s st=%d len=%lu", tag, st, (unsigned long)len);
	/* in-place use is guaranteed only when the buffer is large enough; a realloc may or may not move */
	if (show_same) printf(" same=%d", r == buf);
	printf(" out=");
	pstr(r);
	if (!r && size > 1) { printf(" buf[0]=%02x", (unsigned char)buf[0]); }
	putchar('\n');
	free(r ? r : buf);
}

static void api_cases(void)
{
	int st;
	char *r;
	size_t len;

	st = 99; r = __cxa_demangle(0, 0, 0, &st); printf("null_name st=%d r=%d\n", st, r != 0);
	st = 99; len = 5; r = __cxa_demangle(0, 0, &len, &st); printf("null_name_len st=%d r=%d len=%lu\n", st, r != 0, (unsigned long)len);
	{
		char *b = malloc(16);
		st = 99; len = 16; r = __cxa_demangle(0, b, &len, &st);
		printf("null_name_buf st=%d r=%d len=%lu\n", st, r != 0, (unsigned long)len);
		st = 99; r = __cxa_demangle("_Z1fv", b, 0, &st);
		printf("buf_without_len st=%d r=%d\n", st, r != 0);
		free(b);
	}
	st = 99; r = __cxa_demangle("_Zzz", 0, 0, &st); printf("invalid st=%d r=%d\n", st, r != 0);
	st = 99; r = __cxa_demangle("", 0, 0, &st); printf("empty st=%d r=%d\n", st, r != 0);
	st = 99; r = __cxa_demangle("_Z", 0, 0, &st); printf("bare_prefix st=%d r=%d\n", st, r != 0);

	/* status NULL must not crash, in success, failure and invalid-args paths */
	r = __cxa_demangle("_Z1fv", 0, 0, 0); printf("status_null_ok r="); pstr(r); putchar('\n'); free(r);
	r = __cxa_demangle("_Zzz", 0, 0, 0); printf("status_null_invalid r=%d\n", r != 0);
	r = __cxa_demangle(0, 0, 0, 0); printf("status_null_null_name r=%d\n", r != 0);

	/* caller buffer large enough: used in place; "_Z1fv" -> "f()" is 4 bytes with the NUL */
	buf_case("big", "_Z1fv", 256, 0, 1);
	buf_case("exact", "_Z1fv", 4, 0, 1);
	buf_case("short_by_one", "_Z1fv", 3, 0, 0);
	buf_case("tiny", "_ZN4dyld17getExecutablePathEv", 2, 0, 0);
	buf_case("one_byte", "_ZN4dyld17getExecutablePathEv", 1, 0, 0);
	{
		size_t zero = 0;
		buf_case("len_zero", "_ZN4dyld17getExecutablePathEv", 64, &zero, 0);
		size_t big = 100000;
		buf_case("len_bigger_than_alloc_unused", "_Z1fv", 64, &big, 1);
	}
	/* an invalid name with a caller buffer: the buffer stays the caller's, untouched */
	buf_case("invalid_buf", "_Zzz", 64, 0, 1);
	/* a long result forces several reallocations */
	buf_case("grow", "_ZNSt6vectorISt4pairIP11ImageLoaderS2_ESaIS3_EE9push_backERKS3_", 8, 0, 0);

	/* deep nesting passes on both sides; the guest's 512 KiB stack is far shallower than the host's 8 MiB, so keep this moderate */
	{
		enum { DEPTH = 3000 };
		char *deep = malloc(8 + 4 * DEPTH);
		strcpy(deep, "_Z1f");
		memset(deep + 4, 'P', DEPTH);
		strcpy(deep + 4 + DEPTH, "i");
		one(deep);
		char *p = deep + 4;
		for (int i = 0; i < DEPTH / 3; i++) { memcpy(p, "PFv", 3); p += 3; }
		for (int i = 0; i < DEPTH / 3; i++) *p++ = 'E';
		*p = 0;
		one(deep);
		free(deep);
	}
	/* a NULL buffer ignores *length on input */
	st = 99; len = 12345; r = __cxa_demangle("_Z1fv", 0, &len, &st); printf("nullbuf_len st=%d len=%lu out=", st, (unsigned long)len); pstr(r); putchar('\n'); free(r);
	/* the same buffer fed back, as test_demangle does */
	{
		char *b = 0;
		size_t l = 0;
		static const char *const seq[] = { "_Z1Av", "_ZN4dyld17getExecutablePathEv", "_Z1fv", "_Zzz", "_Z1A1B1C" };
		for (unsigned i = 0; i < sizeof seq / sizeof seq[0]; i++) {
			st = 99;
			r = __cxa_demangle(seq[i], b, &l, &st);
			printf("reuse%u st=%d len=%lu out=", i, st, (unsigned long)l);
			pstr(r);
			putchar('\n');
			if (r) b = r;
		}
		free(b);
	}
}

static void corpus_cases(void)
{
	unsigned n = (unsigned)(sizeof corpus / sizeof corpus[0]);
	for (unsigned i = 0; i < n; i++) {
		const char *m = corpus[i];
		printf("%u ", i);
		one(m);
		size_t l = strlen(m);
		/* truncations walk the error paths of every production */
		if (l > 2) {
			char *t = malloc(l + 1);
			memcpy(t, m, l + 1);
			t[l - 1] = 0;
			printf("%u- ", i);
			one(t);
			t[l / 2] = 0;
			printf("%u/ ", i);
			one(t);
			free(t);
		}
		if (i % 97 == 0) one_nolen(m);
	}
}

static void cases_run(void)
{
	printf("corpus %u\n", (unsigned)(sizeof corpus / sizeof corpus[0]));
	api_cases();
	corpus_cases();
}
#endif
