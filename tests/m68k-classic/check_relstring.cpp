// SPDX-License-Identifier: GPL-3.0-only
// RelString and EqualString of CarbonCore (StringCompare.cpp), built for the host and compared with the answers of macOS 26.1
// for every pair of one-byte strings in the four flag modes (relstring-macos26.txt, a black-box probe of the public API: all
// 4 x 65536 pairs must agree), plus two-byte and multi-byte probe cases, antisymmetry and TextOrder antisymmetry. The Mac headers are replaced
// by relstring-shim/. The strip and upper case tables below are only for TextOrder: TextUtils.cpp builds them with
// CoreFoundation, so here they are the same tables made once from the Unicode decomposition and upper case mapping of the
// Mac Roman characters.
#include <CarbonCore/StringCompare.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef RELSTRING_DATA
#error RELSTRING_DATA must name relstring-macos26.txt
#endif

static const unsigned char g_strip[128] = {
	0x41, 0x41, 0x43, 0x45, 0x4E, 0x4F, 0x55, 0x61, 0x61, 0x61, 0x61, 0x61, 0x61, 0x63, 0x65, 0x65,
	0x65, 0x65, 0x69, 0x69, 0x69, 0x69, 0x6E, 0x6F, 0x6F, 0x6F, 0x6F, 0x6F, 0x75, 0x75, 0x75, 0x75,
	0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0x3D, 0xAE, 0xAF,
	0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF,
	0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0x41, 0x41, 0x4F, 0xCE, 0xCF,
	0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0x79, 0x59, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF,
	0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0x41, 0x45, 0x41, 0x45, 0x45, 0x49, 0x49, 0x49, 0x49, 0x4F, 0x4F,
	0xF0, 0x4F, 0x55, 0x55, 0x55, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
};
static const unsigned char g_upper[128] = {
	0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0xE7, 0xCB, 0xE5, 0x80, 0xCC, 0x81, 0x82, 0x83, 0xE9,
	0xE6, 0xE8, 0xEA, 0xED, 0xEB, 0xEC, 0x84, 0xEE, 0xF1, 0xEF, 0x85, 0xCD, 0xF2, 0xF4, 0xF3, 0x86,
	0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF,
	0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xAE, 0xAF,
	0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCE,
	0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD9, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF,
	0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF,
	0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0x49, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
};

unsigned char macRomanStripDiacritic(unsigned char c) { return c < 0x80 ? c : g_strip[c - 0x80]; }
unsigned char macRomanUpper(unsigned char c) { return c < 0x80 ? (c >= 'a' && c <= 'z' ? c - 32 : c) : g_upper[c - 0x80]; }

static int g_failures;


static int hexval(int c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

// decodes the line with the given prefix ("REL 0 1 ") into 65536 values: 2 bits (REL) or 1 bit (EQ) each
static unsigned char* load(const char* path, const char* prefix, int bits)
{
	FILE* f = fopen(path, "r");
	if (!f) { printf("cannot open %s\n", path); exit(1); }
	size_t cap = 1 << 17;
	char* line = (char*) malloc(cap);
	unsigned char* out = (unsigned char*) calloc(65536, 1);
	int found = 0;
	while (fgets(line, (int) cap, f))
	{
		if (strncmp(line, prefix, strlen(prefix)) != 0)
			continue;
		const char* p = line + strlen(prefix);
		for (int i = 0; i < 65536 / (8 / bits); i++)
		{
			int v = hexval(p[2 * i]) * 16 + hexval(p[2 * i + 1]);
			for (int k = 0; k < 8 / bits; k++)
				out[i * (8 / bits) + k] = (unsigned char) ((v >> (bits * k)) & ((1 << bits) - 1));
		}
		found = 1;
	}
	fclose(f);
	free(line);
	if (!found) { printf("no line %s in %s\n", prefix, path); exit(1); }
	return out;
}

static void pas(unsigned char* s, const char* bytes, int n) { s[0] = (unsigned char) n; memcpy(s + 1, bytes, (size_t) n); }

int main(void)
{
	for (int cs = 0; cs < 2; cs++)
	for (int ds = 0; ds < 2; ds++)
	{
		char prefix[32];
		snprintf(prefix, sizeof prefix, "REL %d %d ", cs, ds);
		unsigned char* rel = load(RELSTRING_DATA, prefix, 2);
		snprintf(prefix, sizeof prefix, "EQ %d %d ", cs, ds);
		unsigned char* eq = load(RELSTRING_DATA, prefix, 1);
		int relBad = 0, eqBad = 0, asym = 0;
		for (int x = 0; x < 256; x++)
			for (int y = 0; y < 256; y++)
			{
				unsigned char a[2] = { 1, (unsigned char) x }, b[2] = { 1, (unsigned char) y };
				int got = RelString(a, b, cs, ds);
				int want = rel[x * 256 + y] == 0 ? 0 : (rel[x * 256 + y] == 1 ? -1 : 1);
				if (got != want)
				{
					relBad++;
				}
				if (EqualString(a, b, cs, ds) != eq[x * 256 + y])
					eqBad++;
				if (got != -RelString(b, a, cs, ds))
					asym++;
			}
		if (relBad || eqBad || asym)
		{
			printf("FAIL mode cs=%d ds=%d: %d RelString and %d EqualString pairs differ from macOS, %d RelString pairs are not antisymmetric\n",
				cs, ds, relBad, eqBad, asym);
			g_failures++;
		}
		// TextOrder has the same levels (without the flags): antisymmetric on every pair of one-byte texts
		if (cs == 0 && ds == 0)
			for (int x = 0; x < 256; x++)
				for (int y = 0; y < 256; y++)
				{
					unsigned char bx = (unsigned char) x, by = (unsigned char) y;
					if (TextOrder(&bx, &by, 1, 1, 0, 0, 0, 0) != -TextOrder(&by, &bx, 1, 1, 0, 0, 0, 0))
					{
						printf("FAIL TextOrder(%02X, %02X) is not antisymmetric\n", x, y);
						g_failures++;
					}
				}
		free(rel);
		free(eq);
	}

	// the two-byte lines of the macOS 26.1 probe: both are decided by the first byte, so they test the one-byte tables again; how
	// the bytes of a longer text combine is tested by the multi-byte probe below
	unsigned char s1[8], s2[8], s3[8], s4[8];
	pas(s1, "ia", 2); pas(s2, "\xF5" "b", 2);
	if (RelString(s1, s2, 0, 0) != -1 || RelString(s2, s1, 0, 0) != 1) { printf("FAIL RelString(ia, F5b)\n"); g_failures++; }
	pas(s3, "ai", 2); pas(s4, "A\xF5", 2);
	if (RelString(s3, s4, 1, 0) != 1 || RelString(s4, s3, 1, 0) != -1) { printf("FAIL RelString(ai, AF5)\n"); g_failures++; }
	if (relstring("ai", "A\xF5", 1, 0) != 1 || relstring("A\xF5", "ai", 1, 0) != -1) { printf("FAIL relstring(ai, AF5)\n"); g_failures++; }

	// the shorter text first when the longer one starts with it (or with bytes of equal rank), in every mode; the texts differ
	// only in length, so this is the length rule of romanOrder and EqualString
	static const struct { const char* shorter; const char* longer; } prefixes[] = {
		{ "ab", "abc" }, { "", "a" }, { "a", "ab" }, { "A", "ab" }, { "a", "AB" }, { "ab", "abz" },
	};
	for (unsigned k = 0; k < sizeof prefixes / sizeof prefixes[0]; k++)
		for (int cs = 0; cs < 2; cs++)
			for (int ds = 0; ds < 2; ds++)
			{
				const char* sh = prefixes[k].shorter;
				const char* lo = prefixes[k].longer;
				unsigned char ps[16], pl[16];
				pas(ps, sh, (int) strlen(sh));
				pas(pl, lo, (int) strlen(lo));
				// "a" against "AB" with the case counting is decided by the first byte (a after A), skip it there
				if (k == 4 && cs)
					continue;
				if (RelString(ps, pl, cs, ds) != -1 || RelString(pl, ps, cs, ds) != 1 ||
					relstring(sh, lo, cs, ds) != -1 || relstring(lo, sh, cs, ds) != 1 || EqualString(ps, pl, cs, ds))
				{
					printf("FAIL prefix case %u mode cs=%d ds=%d\n", k, cs, ds);
					g_failures++;
				}
			}
	// Multi-byte probe of macOS 26.1 (arm64, black-box, both argument orders): the bytes of a longer text combine from the left by
	// their ranks, e.g. RelString("aa", "Ab", 1, 0) is 1 (a after A decides), not -1 as a comparison by levels would give.
	static const struct { const char* a; const char* b; int cs, ds, rel, equal; } multi[] = {
		{ "aa", "Ab", 0, 0, -1, 0 },
		{ "aa", "Ab", 0, 1, -1, 0 },
		{ "aa", "Ab", 1, 0, 1, 0 },
		{ "aa", "Ab", 1, 1, 1, 0 },
		{ "\x8E" "b", "ec", 0, 0, -1, 0 },
		{ "\x8E" "b", "ec", 0, 1, 1, 0 },
		{ "\x8E" "b", "ec", 1, 0, -1, 0 },
		{ "\x8E" "b", "ec", 1, 1, 1, 0 },
		{ "\xAE" "b", "aa", 0, 0, 1, 0 },
		{ "\xAE" "b", "aa", 0, 1, 1, 0 },
		{ "\xAE" "b", "aa", 1, 0, -1, 0 },
		{ "\xAE" "b", "aa", 1, 1, -1, 0 },
		{ "Ab", "aB", 0, 0, 0, 1 },
		{ "Ab", "aB", 0, 1, 0, 1 },
		{ "Ab", "aB", 1, 0, -1, 0 },
		{ "Ab", "aB", 1, 1, -1, 0 },
		{ "ab", "abc", 0, 0, -1, 0 },
		{ "ab", "abc", 0, 1, -1, 0 },
		{ "ab", "abc", 1, 0, -1, 0 },
		{ "ab", "abc", 1, 1, -1, 0 },
	};
	for (unsigned k = 0; k < sizeof multi / sizeof multi[0]; k++)
	{
		unsigned char pa[16], pb[16];
		pas(pa, multi[k].a, (int) strlen(multi[k].a));
		pas(pb, multi[k].b, (int) strlen(multi[k].b));
		if (RelString(pa, pb, multi[k].cs, multi[k].ds) != multi[k].rel || RelString(pb, pa, multi[k].cs, multi[k].ds) != -multi[k].rel ||
			relstring(multi[k].a, multi[k].b, multi[k].cs, multi[k].ds) != multi[k].rel ||
			EqualString(pa, pb, multi[k].cs, multi[k].ds) != multi[k].equal || EqualString(pb, pa, multi[k].cs, multi[k].ds) != multi[k].equal)
		{
			printf("FAIL multi-byte case %u (cs=%d ds=%d)\n", k, multi[k].cs, multi[k].ds);
			g_failures++;
		}
	}

	unsigned char e0[1] = { 0 };
	if (RelString(e0, e0, 0, 0) != 0 || RelString(e0, e0, 1, 1) != 0 || !EqualString(e0, e0, 1, 1)) { printf("FAIL empty strings\n"); g_failures++; }
	return g_failures ? 1 : 0;
}
