// Copyright (C) 2026 Lubos Dolezel
//
// The Pascal string helpers PLstrcpy, PLstrcat, PLstrcmp and PLstrlen, and the text calls UppercaseText, LowercaseText and
// IdenticalText. The expected values are what Mac OS X 10.14.4 (i386) gives for the same calls (marked "observed"); the
// Pascal string helpers are also checked on x86_64.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int is_pstr(const unsigned char *p, const char *text)
{
	return p[0] == strlen(text) && memcmp(p + 1, text, p[0]) == 0;
}

static void test_pascal_strings(void)
{
	unsigned char d[300];
	memset(d, 0xEE, sizeof d);

	// PLstrcpy and PLstrcat give the destination back (observed)
	CHECK(PLstrcpy(d, (const unsigned char *) "\003abc") == d);
	CHECK(is_pstr(d, "abc"));
	CHECK(PLstrcat(d, (const unsigned char *) "\002de") == d);
	CHECK(is_pstr(d, "abcde"));
	CHECK(PLstrlen(d) == 5);
	CHECK(PLstrlen((const unsigned char *) "\000") == 0);

	// A result longer than 255 bytes is cut off at 255 (observed)
	unsigned char big[256], big2[256];
	memset(big, 'x', 256); big[0] = 200;
	memset(big2, 'y', 256); big2[0] = 100;
	PLstrcpy(d, big);
	PLstrcat(d, big2);
	CHECK(d[0] == 255);
	CHECK(d[200] == 'x' && d[201] == 'y' && d[255] == 'y');

	// The result is the difference of the first bytes that differ, as unsigned bytes; for a string that is a prefix of the other
	// it is -1 or 1 (observed)
	CHECK(PLstrcmp((const unsigned char *) "\003abc", (const unsigned char *) "\003abc") == 0);
	CHECK(PLstrcmp((const unsigned char *) "\003abc", (const unsigned char *) "\003abd") == -1);
	CHECK(PLstrcmp((const unsigned char *) "\003abd", (const unsigned char *) "\003abc") == 1);
	CHECK(PLstrcmp((const unsigned char *) "\003ABC", (const unsigned char *) "\003abc") == -32);
	CHECK(PLstrcmp((const unsigned char *) "\003abc", (const unsigned char *) "\003xyz") == -23);
	CHECK(PLstrcmp((const unsigned char *) "\001\377", (const unsigned char *) "\001a") == 158);
	CHECK(PLstrcmp((const unsigned char *) "\001a", (const unsigned char *) "\001\377") == -158);
	CHECK(PLstrcmp((const unsigned char *) "\001a", (const unsigned char *) "\004abcd") == -1);
	CHECK(PLstrcmp((const unsigned char *) "\004abcd", (const unsigned char *) "\001a") == 1);
	CHECK(PLstrcmp((const unsigned char *) "\000", (const unsigned char *) "\000") == 0);
}

#if !__LP64__
static void test_text_case(void)
{
	// Mac Roman: 0x8A a diaeresis, 0x8E e acute, 0x9F u diaeresis, 0xCB A grave, 0xD8 y diaeresis, 0xE5 A circumflex,
	// 0x9A o diaeresis (observed)
	const unsigned char in[10] = { 'a', 'z', 0x8a, 0x8e, 0x9f, 0xcb, 'Q', 0xd8, 0xe5, 0x9a };
	const unsigned char up[10] = { 'A', 'Z', 0x80, 0x83, 0x86, 0xcb, 'Q', 0xd9, 0xe5, 0x85 };
	const unsigned char lo[10] = { 'a', 'z', 0x8a, 0x8e, 0x9f, 0x88, 'q', 0xd8, 0x89, 0x9a };
	unsigned char t[10];

	memcpy(t, in, 10); UppercaseText((char *) t, 10, smRoman); CHECK(memcmp(t, up, 10) == 0);
	memcpy(t, in, 10); UppercaseText((char *) t, 10, smSystemScript); CHECK(memcmp(t, up, 10) == 0);
	memcpy(t, in, 10); LowercaseText((char *) t, 10, smRoman); CHECK(memcmp(t, lo, 10) == 0);

	// Another script converts only the ASCII letters (observed)
	const unsigned char jp[10] = { 'A', 'Z', 0x8a, 0x8e, 0x9f, 0xcb, 'Q', 0xd8, 0xe5, 0x9a };
	memcpy(t, in, 10); UppercaseText((char *) t, 10, smJapanese); CHECK(memcmp(t, jp, 10) == 0);

	// Nothing is converted beyond the length (observed)
	memcpy(t, in, 10); UppercaseText((char *) t, 0, smRoman); CHECK(memcmp(t, in, 10) == 0);
	memcpy(t, in, 10); UppercaseText((char *) t, 3, smRoman); CHECK(t[0] == 'A' && t[1] == 'Z' && t[2] == 0x80 && t[3] == 0x8e);
}

static void test_identical_text(void)
{
	// 0 for text that is the same without regard to case and diacritical marks, 1 otherwise (observed)
	CHECK(IdenticalText("abc", "abc", 3, 3, NULL) == 0);
	CHECK(IdenticalText("abc", "ABC", 3, 3, NULL) == 0);
	CHECK(IdenticalText("\x8a", "\x80", 1, 1, NULL) == 0);
	CHECK(IdenticalText("a", "\x88", 1, 1, NULL) == 0);
	CHECK(IdenticalText("e", "\x8e", 1, 1, NULL) == 0);
	CHECK(IdenticalText("", "", 0, 0, NULL) == 0);
	CHECK(IdenticalText("ab", "abc", 2, 3, NULL) == 1);
	CHECK(IdenticalText("abc", "ab", 3, 2, NULL) == 1);
	CHECK(IdenticalText("a", "b", 1, 1, NULL) == 1);
	CHECK(IdenticalText("b", "a", 1, 1, NULL) == 1);
	CHECK(IdenticalText("1", "2", 1, 1, NULL) == 1);
}
#endif

int main(void)
{
	test_pascal_strings();
#if !__LP64__
	test_text_case();
	test_identical_text();
#endif
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
