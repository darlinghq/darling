// Copyright (C) 2026 Lubos Dolezel
//
// A program that links against Carbon alone and uses numtostring, relstring and lowMem, which Carbon re-exports from CarbonCore
// (a program that references them fails to load without the symbols, "Symbol not found: _numtostring"). It must load and
// the values must be those of carboncore_string_compare.c.
#if defined(__ppc__)
#include <CarbonCore/CarbonCore.h>
#else
#include <Carbon/Carbon.h>
#endif
#include <stdio.h>
#include <string.h>

extern unsigned char lowMem[];

int main(void)
{
	int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

	char text[32];
	numtostring(-4711, text);
	CHECK(strcmp(text, "-4711") == 0);
	CHECK(relstring("abc", "ABC", 0, 0) == 0);
	CHECK(relstring("abc", "ABC", 1, 0) == 1);
	CHECK(relstring("caf\x8e", "cafe", 0, 1) == 1);
	CHECK(RelString((const unsigned char*) "\1a", (const unsigned char*) "\1b", 0, 0) == -1);
	CHECK(lowMem[0] == 0);

	if (failures)
	{
		printf("FAIL carbon_string_link\n");
		return 1;
	}
	printf("PASS carbon_string_link\n");
	return 0;
}
