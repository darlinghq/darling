// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(void)
{
	const Str255 source = {5, 'a', 0, 'c', 'a', 'd'};
	const Str255 prefix = {2, 'a', 0};
	const Str255 set = {2, 'a', 0};
	const Str255 search = {2, 'c', 'a'};
	const Str255 missing = {1, 'z'};
	Str255 copy;

	CHECK(PLstrncmp(source, prefix, 2) == 0);
	CHECK(PLstrncmp(source, prefix, 3) > 0);
	CHECK(PLstrncpy(copy, source, 3) == copy && copy[0] == 3 && memcmp(copy + 1, source + 1, 3) == 0);
	CHECK(PLstrncat(copy, search, 1) == copy && copy[0] == 4 && copy[4] == 'c');
	copy[0] = 254;
	CHECK(PLstrncat(copy, search, 2) == copy && copy[0] == 255 && copy[255] == 'c');
	CHECK(PLstrrchr(source, 'a') == (Ptr) (source + 4));
	CHECK(PLstrpbrk(source, set) == (Ptr) (source + 1));
	CHECK(PLstrpbrk(source, missing) == NULL);
	CHECK(PLstrspn(source, set) == 2);
	CHECK(PLstrstr(source, search) == (Ptr) (source + 3));
	CHECK(PLstrstr(source, missing) == NULL);
	CHECK(PLpos(source, search) == 3 && PLpos(source, missing) == 0);
	return 0;
}
