/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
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

#include <errno.h>

// libSystem re-exports this library on macOS, and the SDK lists the symbol. Without the library, a weak
// import of the symbol from libSystem is bound to address 0 and an unguarded call jumps there.
//
// QUIRK: reports a non-zero result ("no answer") without touching any argument. The value (ENOENT) is a
// choice made here, not an observed macOS result: macOS answers 0 and fills in an answer for a known
// domain, and EINVAL for an invalid one. Darling has no source of eligibility answers, and a non-zero
// result is the conservative answer for a caller that checks the result.
// Evidence: black-box observation of the library on macOS 26.7.3 (it exists there, is re-exported by
// libSystem and has 18 exports; calling it with a domain and two out-pointers returned 0 and wrote
// a small integer, with domain 0 it returned EINVAL), plus inference (weakest tier) for the choice of
// the non-zero value. The library does not exist on macOS 10.14.4. The Mac probe is not part of the
// test, which cannot reproduce a macOS answer on Darling.
// Test: tests/src/os_eligibility_get_domain_answer.c (guest test).
//
// The signature is not documented, so the function takes no parameters: it reads no argument, which is
// ABI-safe for a caller passing any.
__attribute__((visibility("default")))
int os_eligibility_get_domain_answer(void)
{
	return ENOENT;
}
