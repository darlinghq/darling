/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds the export tables of a loader section byte by byte from Figures 8-22 to 8-24 and Listing 8-7
   and checks the hash word, the lookup by name and the accessor by index. The hash words and slots
   below are constants worked out from the algorithm of "The Name to Hash Word Function" and "The Hash
   Word to Hash Index Function", not computed by the code under test. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#define Z28 "zzzzzzzzzzzzzzzzzzzzzzzzzzzz"
#define ALPHA "abcdefghijklmnopqrstuvwxyz"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s (line %d)\n", name, __LINE__); failures++; } } while (0)
#define CHECK_STATUS(name, got, want) CHECK(name, (got) == (want))

/* GUESS.tsv G39 (the arithmetic shift) and G40 (NUL and length) */
static void test_hash_word(void)
{
	char run[27];

	CHECK("hash of empty name", pef_hash_word("", 0) == 0);
	CHECK("hash a", pef_hash_word("a", 1) == 0x00010061);
	CHECK("hash ab", pef_hash_word("ab", 2) == 0x000200A0);
	CHECK("hash abc", pef_hash_word("abc", 3) == 0x00030123);
	CHECK("hash abcd", pef_hash_word("abcd", 4) == 0x00040222);
	CHECK("hash zz", pef_hash_word("zz", 2) == 0x0002008E);
	CHECK("hash of 26 letters", pef_hash_word(ALPHA, 26) == 0x001A02D0);
	CHECK("hash of 28 z, arithmetic shift", pef_hash_word(Z28, 28) == 0x001C8FC3);
	CHECK("two names, one word (aag)", pef_hash_word("aag", 3) == 0x00030121);
	CHECK("two names, one word (aba)", pef_hash_word("aba", 3) == 0x00030121);
	CHECK("NUL ends the name", pef_hash_word("ab\0cd", 5) == 0x000200A0);
	CHECK("len ends the name", pef_hash_word("abc", 2) == 0x000200A0);
	CHECK("hash of a byte above 0x7F", pef_hash_word("\xff", 1) == 0x000100FF);
	CHECK("hash of two bytes above 0x7F", pef_hash_word("\xff\xfe", 2) == 0x00020100);
	memset(run, 'z', sizeof run);
	CHECK("26 z's, sign copy not yet visible", pef_hash_word(run, 26) == 0x001ACBD3);
	CHECK("27 z's, sign copied", pef_hash_word(run, 27) == 0x001B7FDE);
	memset(run, 0xFF, sizeof run);
	CHECK("25 bytes of 0xFF", pef_hash_word(run, 25) == 0x00194A97);
	CHECK("26 bytes of 0xFF, sign copied", pef_hash_word(run, 26) == 0x001A4FD4);
}

static void test_hash_index(void)
{
	/* 0x00010061 ^ (0x00010061 >> 2 = 0x00004018) = 0x00014079; the low two bits are 01 */
	CHECK("index of a, 4 slots", pef_hash_index(0x00010061, 2) == 1);
	CHECK("index of ab, 4 slots", pef_hash_index(0x000200A0, 2) == 0);
	CHECK("index of abc, 4 slots", pef_hash_index(0x00030123, 2) == 3);
	CHECK("index of gCounter, 4 slots", pef_hash_index(0x00082BE8, 2) == 2);
	CHECK("index, 1 slot", pef_hash_index(0x00030123, 0) == 0);
	CHECK("index of a, 8 slots", pef_hash_index(0x00010061, 3) == 5);
	CHECK("index of ab, 8 slots", pef_hash_index(0x000200A0, 3) == 4);
	CHECK("index of abc, 8 slots", pef_hash_index(0x00030123, 3) == 7);
}

int main(void)
{
	test_hash_word();
	test_hash_index();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
