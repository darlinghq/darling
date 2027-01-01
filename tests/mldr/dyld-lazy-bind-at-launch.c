/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// Covers a dyld quirk (dyld bindLazyPointersAtLaunch): on arm64, the lazy pointers of an image linked with dyld
// info (not chained fixups) are bound before the program runs, so no stub goes through the stub helper. Build it
// for arm64 macOS 11 (that target links with dyld info and lazy pointers). Exits 0 and prints PASS;
// 1: a lazy pointer still leads to the stub helper before its first call; 2: the program has no lazy pointers
// (linked with chained fixups); 3: a bound function did not work.

#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
	unsigned long pointers_size = 0, helper_size = 0;
	uintptr_t* pointers = (uintptr_t*)getsectiondata(&_mh_execute_header, "__DATA", "__la_symbol_ptr", &pointers_size);
	const uint8_t* helper = getsectiondata(&_mh_execute_header, "__TEXT", "__stub_helper", &helper_size);
	if (!pointers || pointers_size < sizeof(uintptr_t))
		return 2;
	for (size_t i = 0; i < pointers_size / sizeof(uintptr_t); i++) {
		const uintptr_t target = pointers[i];
		if (helper && target >= (uintptr_t)helper && target < (uintptr_t)helper + helper_size) {
			printf("lazy pointer %zu still leads to the stub helper\n", i);
			return 1;
		}
	}
	// The first calls of these functions go through the pointers checked above.
	char buffer[16];
	if (getppid() <= 0 || snprintf(buffer, sizeof(buffer), "%d", 42) != 2 || strcmp(buffer, "42") != 0 ||
		labs(strtol("-7", NULL, 10)) != 7)
		return 3;
	puts("PASS");
	return 0;
}
