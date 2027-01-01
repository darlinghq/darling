/* SPDX-License-Identifier: GPL-3.0-only */
/* scanprobe: sscanf over a table of format and input pairs; each row prints the return value and the converted values. The host's
 * output is the reference. Inputs that overflow a conversion are left out: the standard leaves them undefined. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* kinds: i int, u unsigned, l long, q long long, h short, H signed char, f float, d double, s string, c char, n count */
static const struct { const char *fmt, *in, *kinds; } rows[] = {
	{ "%d", "42", "i" }, { "%d", "-17", "i" }, { "%d", "  +8", "i" }, { "%d", "x", "i" }, { "%d", "", "i" }, { "%d", "   ", "i" },
	{ "%d %d", "1 2", "ii" }, { "%d %d", "1", "ii" }, { "%d %d", "1 x", "ii" }, { "%d,%d", "1,2", "ii" }, { "%d,%d", "1;2", "ii" },
	{ "%i", "0x1f", "i" }, { "%i", "017", "i" }, { "%i", "19", "i" }, { "%i", "0", "i" }, { "%i", "-0x10", "i" },
	{ "%u", "4000000000", "u" }, { "%x", "ff", "u" }, { "%x", "0xFF", "u" }, { "%x", "zz", "u" }, { "%o", "777", "u" },
	{ "%ld", "1234567890123", "l" }, { "%lld", "-9000000000000000000", "q" }, { "%hd", "123", "h" }, { "%hhd", "77", "H" },
	{ "%f", "3.25", "f" }, { "%lf", "-1.5e3", "d" }, { "%e", "2.5E-2", "f" }, { "%g", ".5", "f" }, { "%lf", "abc", "d" }, { "%lf%lf", "1.5 2.5", "dd" },
	{ "%s", "hello world", "s" }, { "%s %s", "a  b", "ss" }, { "%s", "  lead", "s" }, { "%c", "x", "c" }, { "%c", " ", "c" },
	{ "%[a-z]", "abc123", "s" }, { "%[^,],%d", "name,5", "si" }, { "%[^,]", "", "s" }, { "%[0-9]", "12ab", "s" },
	{ "%d%n", "12 x", "in" }, { "%d %n", "12   x", "in" }, { "%*d %d", "1 2", "i" }, { "%5d", "1234567", "i" }, { "%2d%2d", "12345", "ii" },
	{ "%%", "%", "" }, { "%d%%", "50%", "i" }, { " %d", "   7", "i" }, { "x%d", "x9", "i" }, { "x%d", "y9", "i" }, { "%d.%d", "3.14", "ii" },
	{ "%3s", "abcdef", "s" }, { "%2c", "abc", "s" }, { "%d%l", "1", "i" }, { "%Ld", "5", "q" }, { "%d", "- 5", "i" }, { "%d", "+", "i" },
};

/* --wide: one non-ASCII character through %lc and %ls. Ours only: the host's C locale takes single bytes. */
static int wide(void)
{
	wchar_t wc = 0;
	int n = sscanf("\xc3\xa9", "%lc", &wc);
	printf("sscanf %%lc -> %d %d\n", n, (int)wc); /* musl counts the width in bytes: -1, see known-issues */
	wchar_t ws[4] = { 0 };
	n = sscanf("\xc3\xa9", "%ls", ws);
	printf("sscanf %%ls -> %d %d\n", n, (int)ws[0]);
	int len = printf("printf %%ls [%ls]\n", L"\xe9");
	printf("length %d\n", len);
	return 0;
}

/* --letter: an unknown letter after a size modifier. Ours only: the host returns 0. */
static int letter(void)
{
	int d = 5;
	const char *volatile f = "%lk"; /* not a literal: the compiler would refuse it */
	printf("sscanf %%lk -> %d\n", sscanf("3", f, &d));
	return 0;
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "--letter")) return letter();
	if (argc > 1 && !strcmp(argv[1], "--wide")) return wide();
	for (unsigned r = 0; r < sizeof rows / sizeof *rows; r++) {
		union { int i; unsigned u; long l; long long q; short h; signed char H; float f; double d; char s[32]; } v[4];
		void *ptr[4];
		memset(v, 0x5a, sizeof v);
		for (int k = 0; k < 4; k++) ptr[k] = &v[k];
		int n = sscanf(rows[r].in, rows[r].fmt, ptr[0], ptr[1], ptr[2], ptr[3]);
		printf("%-10s %-22s -> %d", rows[r].fmt, rows[r].in, n);
		int done = 0; /* conversions that assign, before this kind */
		for (int k = 0; rows[r].kinds[k] && done <= n; k++) {
			if (rows[r].kinds[k] != 'n' && ++done > n) break;
			switch (rows[r].kinds[k]) {
			case 'i': case 'n': printf(" %d", v[k].i); break;
			case 'u': printf(" %u", v[k].u); break;
			case 'l': printf(" %ld", v[k].l); break;
			case 'q': printf(" %lld", v[k].q); break;
			case 'h': printf(" %d", v[k].h); break;
			case 'H': printf(" %d %d", v[k].H, (unsigned char)v[k].s[1]); break; /* and the byte after it */
			case 'f': printf(" %.6g", v[k].f); break;
			case 'd': printf(" %.10g", v[k].d); break;
			case 's': printf(" [%.31s]", v[k].s); break;
			case 'c': printf(" [%c]", v[k].s[0]); break;
			}
		}
		printf("\n");
	}
	return 0;
}
