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

// libSystem re-exports this library on macOS. Without it, a weak import of this symbol from
// libSystem is bound to address 0 and an unguarded call jumps there.
//
// QUIRK: reports a non-zero result ("no answer"), a value chosen here, not an observed macOS one.
// Evidence: inference (weakest tier, needs maintainer approval): a crash on the unbound weak import
// of this symbol was observed at runtime in an application launched under Darling; the non-zero result is the
// conservative reading of that failure. No macOS value was observed.
// Test: tests/src/os_eligibility_get_domain_answer.c (manual guest test).
//
// The signature is unknown, so the function takes no parameters: it reads no argument, which is
// ABI-safe for a caller passing any.
__attribute__((visibility("default")))
int os_eligibility_get_domain_answer(void)
{
	return ENOENT;
}
