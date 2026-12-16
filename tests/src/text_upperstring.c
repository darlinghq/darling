// Copyright (C) 2026 Lubos Dolezel
//
// UpperString, the upper-casing of the Macintosh file system (32-bit only): it converts the letters up to the code $D8 and strips the
// diacritical marks when diacSens is FALSE. (Inside Macintosh: Text, Chapter 5, "UpperString" and Table 5-2.)
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP text_upperstring (32-bit only)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// A Pascal string from a C string (the bytes are Mac OS Roman)
static void P(unsigned char *d, const char *s) { size_t n = strlen(s); d[0] = (unsigned char) n; memcpy(d + 1, s, n); }

static int upper(const char *s, int diacSens, const char *expected)
{
	unsigned char x[256];
	P(x, s);
	UpperString(x, diacSens);
	return x[0] == strlen(expected) && memcmp(x + 1, expected, x[0]) == 0;
}

int main(void)
{
	// UpperString: letters up to the code $D8 to upper case; the marks stay when diacSens is TRUE and go when it is FALSE
	CHECK(upper("abcxyz", 1, "ABCXYZ") && upper("abcxyz", 0, "ABCXYZ"));
	CHECK(upper("a1_-", 1, "A1_-"));
	CHECK(upper("\x8E", 1, "\x83") && upper("\x8E", 0, "E"));   // e acute
	CHECK(upper("\x96", 1, "\x84") && upper("\x96", 0, "N"));   // n tilde
	CHECK(upper("\x8A\x8C\x9A\x9F", 1, "\x80\x81\x85\x86") && upper("\x8A\x8C\x9A\x9F", 0, "AAOU"));
	CHECK(upper("\x83", 0, "E"));   // an upper case letter with a mark loses it
	CHECK(upper("\xBE", 1, "\xAE") && upper("\xCF", 1, "\xCE"));   // the ligatures
	CHECK(upper("\xDA\xE5\xF0", 0, "\xDA\xE5\xF0"));   // codes above $D8 stay
	CHECK(upper("", 1, "") && upper("", 0, ""));

	if (g_failures) {
		printf("FAILED %d checks\n", g_failures);
		return 1;
	}
	printf("PASSED (UpperString)\n");
	return 0;
}

#endif
