/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <stddef.h>

#if defined(__has_attribute)
#if __has_attribute(no_builtin)
#define COREUTILS_NO_BUILTIN_STRNLEN __attribute__((no_builtin))
#endif
#endif
#ifndef COREUTILS_NO_BUILTIN_STRNLEN
#define COREUTILS_NO_BUILTIN_STRNLEN
#endif

/* CoreUtils historically exports strnlen on macOS and some callers bind it directly
   from CoreUtils.framework. Implement POSIX strnlen inline to avoid self-recursion. */
COREUTILS_NO_BUILTIN_STRNLEN
size_t strnlen(const char *s, size_t maxlen) {
	size_t n = 0;
	while (n < maxlen && s[n] != '\0')
		n++;
	return n;
}
