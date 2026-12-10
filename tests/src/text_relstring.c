// Copyright (C) 2026 Lubos Dolezel
//
// RelString and UpperString, the string comparison and upper-casing of the Macintosh file system (32-bit only): the order of the
// characters is that of their codes after the diacritical marks are removed (diacSens FALSE) and lower case becomes upper case
// (caseSens FALSE); the ligatures fall between their first letter and the next; a shorter string that is the start of a longer
// one comes first; UpperString converts the letters up to the code $D8 and strips the diacritical marks when diacSens is FALSE.
// (Inside Macintosh: Text, Chapter 5, "RelString", "UpperString" and Table 5-2.)
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP text_relstring (32-bit only)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// A Pascal string from a C string (the bytes are Mac OS Roman)
static void P(unsigned char *d, const char *s) { size_t n = strlen(s); d[0] = (unsigned char) n; memcpy(d + 1, s, n); }

static short rel(const char *a, const char *b, int caseSens, int diacSens)
{
	unsigned char x[256], y[256];
	P(x, a); P(y, b);
	return RelString(x, y, caseSens, diacSens);
}

static int upper(const char *s, int diacSens, const char *expected)
{
	unsigned char x[256];
	P(x, s);
	UpperString(x, diacSens);
	return x[0] == strlen(expected) && memcmp(x + 1, expected, x[0]) == 0;
}

int main(void)
{
	// the order is the order of the characters, the shorter string first
	CHECK(rel("abc", "abc", 0, 0) == 0 && rel("abc", "abc", 1, 1) == 0);
	CHECK(rel("abc", "abd", 0, 0) == -1 && rel("abd", "abc", 0, 0) == 1);
	CHECK(rel("ab", "abc", 0, 0) == -1 && rel("abc", "ab", 0, 0) == 1);
	CHECK(rel("", "", 0, 0) == 0 && rel("", "a", 0, 0) == -1 && rel("a", "", 0, 0) == 1);
	// case counts only when asked for: with it, upper case letters (codes 65 to 90) come before lower case ones
	CHECK(rel("abc", "ABC", 0, 0) == 0 && rel("ABC", "abc", 0, 1) == 0);
	CHECK(rel("abc", "ABC", 1, 0) == 1 && rel("ABC", "abc", 1, 0) == -1);
	CHECK(rel("a", "B", 0, 0) == -1 && rel("B", "a", 0, 0) == 1);
	CHECK(rel("a", "B", 1, 0) == 1);   // 'a' (97) is above 'B' (66) when case counts
	// diacritical marks count only when asked for: e with an acute accent (code $8E) is an e, or comes after every plain letter
	CHECK(rel("\x8E", "e", 0, 0) == 0 && rel("e", "\x8E", 1, 0) == 0);
	CHECK(rel("\x8E", "f", 0, 0) == -1 && rel("f", "\x8E", 0, 0) == 1);
	CHECK(rel("\x8E", "e", 0, 1) == 1 && rel("e", "\x8E", 0, 1) == -1);
	CHECK(rel("\x8E", "f", 0, 1) == 1);
	CHECK(rel("caf\x8E", "cafe", 0, 0) == 0 && rel("caf\x8E", "cafe", 0, 1) == 1);
	CHECK(rel("\x8E", "\x83", 0, 1) == 0 && rel("\x8E", "\x83", 1, 1) == 1);   // e acute and E acute: equal without case
	// the ligatures fall between their first letter and the next one: ae and the sharp s
	CHECK(rel("\xBE", "a", 0, 0) == 1 && rel("\xBE", "b", 0, 0) == -1);
	CHECK(rel("a", "\xBE", 1, 1) == -1 && rel("\xBE", "b", 1, 1) == -1);
	CHECK(rel("\xAE", "A", 0, 0) == 1 && rel("\xAE", "B", 0, 0) == -1);
	CHECK(rel("\xCF", "o", 0, 0) == 1 && rel("\xCF", "p", 0, 0) == -1);
	CHECK(rel("\xA7", "s", 0, 0) == 1 && rel("\xA7", "t", 0, 0) == -1);
	CHECK(rel("\xBE", "\xAE", 0, 0) == 0 && rel("\xBE", "\xAE", 1, 0) == 1);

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

	// EqualString agrees with RelString on what is equal
	{
		unsigned char a[256], b[256];
		P(a, "Caf\x8E"); P(b, "CAFE");
		CHECK(EqualString(a, b, 0, 0) && RelString(a, b, 0, 0) == 0);
		CHECK(!EqualString(a, b, 0, 1) && RelString(a, b, 0, 1) != 0);
		CHECK(!EqualString(a, b, 1, 0) && RelString(a, b, 1, 0) != 0);
	}

	if (g_failures) {
		printf("FAILED %d checks\n", g_failures);
		return 1;
	}
	printf("PASSED (RelString and UpperString)\n");
	return 0;
}

#endif
