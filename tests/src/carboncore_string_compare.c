// Copyright (C) 2026 Lubos Dolezel
//
// The C string forms of the Text Utilities in CarbonCore: numtostring (NumToString for a C string: the decimal digits of a
// long and a terminating zero byte), relstring and RelString (the order of two Mac Roman strings, -1, 0 or 1, with the case
// and the diacritical marks counting only if asked for) and the data symbol lowMem. The order cases are the observations of
// RelString and relstring on macOS 10.14.4 and 26.7.3 (x86_64, vd-upstream/mac-probes/host5-relstring-probe.c): the two
// versions gave the same answer for every case. Built for x86_64, i386 and ppc.
#if defined(__ppc__)
#include <CarbonCore/CarbonCore.h>
#else
#include <CoreServices/CoreServices.h>
#endif
#include <limits.h>
#include <stdio.h>
#include <string.h>

// the symbol is not declared by a public header; its size is not known either, only that the first bytes are zero
extern unsigned char lowMem[];

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void test_numtostring(void)
{
	static const long values[] = { 0, 1, -1, 9, 10, -10, 12345, -12345, 2147483647L, -2147483647L - 1, LONG_MAX, LONG_MIN };
	for (unsigned i = 0; i < sizeof values / sizeof values[0]; i++)
	{
		char buffer[40], expected[40];
		memset(buffer, 'Z', sizeof buffer);
		numtostring(values[i], buffer);
		snprintf(expected, sizeof expected, "%ld", values[i]);
		if (strcmp(buffer, expected) != 0)
			printf("numtostring(%ld) = \"%s\", expected \"%s\"\n", values[i], buffer, expected);
		CHECK(strcmp(buffer, expected) == 0);
		// nothing is written after the zero byte
		CHECK(buffer[strlen(expected) + 1] == 'Z');
#if !__LP64__
		// the Pascal string of NumToString has the same digits
		Str255 text;
		NumToString(values[i], text);
		CHECK(text[0] == strlen(expected) && memcmp(&text[1], expected, text[0]) == 0);
#endif
	}
	numtostring(5, NULL);   // no output, no crash
}

// the answers for the flags (case, marks) = (no, no), (yes, no), (no, yes), (yes, yes)
static const struct {
	const char* a;
	const char* b;
	int expected[4];
} g_order[] = {
	{ "abc", "abc", { 0, 0, 0, 0 } },
	{ "abc", "ABC", { 0, 1, 0, 1 } },
	{ "ABC", "abc", { 0, -1, 0, -1 } },
	{ "abc", "abd", { -1, -1, -1, -1 } },
	{ "ab", "abc", { -1, -1, -1, -1 } },
	{ "abc", "ab", { 1, 1, 1, 1 } },
	{ "", "", { 0, 0, 0, 0 } },
	{ "", "a", { -1, -1, -1, -1 } },
	// Mac Roman: 0x8E is e with an acute accent, 0x83 the capital one, 0x8F e with a grave accent, 0x90 e with a circumflex
	{ "caf\x8e", "cafe", { 0, 0, 1, 1 } },
	{ "cafe", "caf\x8e", { 0, 0, -1, -1 } },
	{ "caf\x8e", "CAFE", { 0, 1, 1, 1 } },
	{ "\x8e", "f", { -1, -1, -1, -1 } },
	{ "e", "\x8e", { 0, 0, -1, -1 } },
	{ "\x8e", "\x83", { 0, 1, 0, 1 } },
	{ "_", "a", { 1, 1, 1, 1 } },
	{ "a", "_", { -1, -1, -1, -1 } },
	{ "Z", "a", { 1, 1, 1, 1 } },
	{ "a", "Z", { -1, -1, -1, -1 } },
	{ "a1", "a", { 1, 1, 1, 1 } },
	{ "ab\x8e", "abf", { -1, -1, -1, -1 } },
	// carboncore_string_compare_quirk_marks_in_code_order: a mark is ordered by the code of the upper case form
	{ "\x8e", "\x8f", { 0, 0, -1, -1 } },
	{ "\x8f", "\x8e", { 0, 0, 1, 1 } },
	{ "\x8e", "\x90", { 0, 0, -1, -1 } },
	{ "\x83", "\x8f", { 0, -1, -1, -1 } },
	{ "\x80", "\x8a", { 0, -1, 0, -1 } },
	{ "a", "\x88", { 0, 0, -1, -1 } },
};

static void test_order(void)
{
	for (unsigned i = 0; i < sizeof g_order / sizeof g_order[0]; i++)
	{
		unsigned char a[256], b[256];
		a[0] = (unsigned char) strlen(g_order[i].a);
		memcpy(&a[1], g_order[i].a, a[0]);
		b[0] = (unsigned char) strlen(g_order[i].b);
		memcpy(&b[1], g_order[i].b, b[0]);
		for (int flags = 0; flags < 4; flags++)
		{
			Boolean caseSensitive = flags & 1, diacSensitive = flags >> 1;
			short c = relstring(g_order[i].a, g_order[i].b, caseSensitive, diacSensitive);
			short p = RelString(a, b, caseSensitive, diacSensitive);
			if (c != g_order[i].expected[flags] || p != g_order[i].expected[flags])
				printf("case %u flags %d: relstring %d RelString %d, expected %d\n", i, flags, c, p, g_order[i].expected[flags]);
			CHECK(c == g_order[i].expected[flags]);
			CHECK(p == g_order[i].expected[flags]);
		}
	}
	// the comparison does not read past the length of a Pascal string: no terminator is needed
	{
		unsigned char a[4] = { 2, 'a', 'b', 'c' }, b[4] = { 2, 'a', 'b', 'd' };
		CHECK(RelString(a, b, 1, 1) == 0);
	}
	// no string is the empty string
	CHECK(relstring(NULL, "", 1, 1) == 0 && relstring(NULL, "a", 1, 1) == -1 && relstring("a", NULL, 1, 1) == 1);
}

// carboncore_string_compare_guess_lowmem_is_zero
static void test_lowmem(void)
{
	int zero = 1;
	for (int i = 0; i < 32; i++)
		if (lowMem[i])
			zero = 0;
	CHECK(zero);
}

int main(void)
{
	test_numtostring();
	test_order();
	test_lowmem();
	if (g_failures)
	{
		printf("FAIL carboncore_string_compare: %d failures\n", g_failures);
		return 1;
	}
	printf("PASS carboncore_string_compare\n");
	return 0;
}
