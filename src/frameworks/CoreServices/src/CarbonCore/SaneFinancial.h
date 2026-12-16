/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The special cases of the SANE financial functions compound and annuity, and the constants of the random number generator,
// for the two implementations that compute them: CarbonCore's fp.h (MathLib.cpp, on the C library's long double) and the 68k
// SANE package Elems68K in libdarling-m68k (on a software 80-bit extended). The numeric type is a parameter: a `Num`
// object supplies the tests, the constants, the exceptions of the special results and the general formulas, so that the tables
// below (Apple Numerics Manual, 2nd ed., chapter 8; Inside Macintosh: PowerPC Numerics, chapter 10) exist in one place.
//
// Num must provide, for its value type T:
//   bool isNaN(T), isInf(T), isZero(T), less(T, T), equal(T, T)
//   T integer(int)             the value of a small integer
//   T infinity(bool negative)
//   T firstNaN(T r, T n)       the NaN of the first NaN operand, quieted
//   T reciprocal(T)           1 / r, for the limit of the annuity over endless periods
//   T invalid(), divideByZero()  the NaN and the infinity that raise those exceptions
//   T compoundValue(T r, T n), annuityValue(T r, T n)   the finite cases, for r above -1 and finite r and n, n nonzero

#ifndef _DARLING_SANE_FINANCIAL_H_
#define _DARLING_SANE_FINANCIAL_H_

namespace sane_financial {

// RandomX: x := (7^5 * x) mod (2^31 - 1)
constexpr unsigned kRandomMultiplier = 16807u;
constexpr unsigned kRandomModulus = 2147483647u;

template <class Num, class T>
T compound(Num& num, T r, T n)
{
	const T zero = num.integer(0);
	const T minusOne = num.integer(-1);

	if (num.isNaN(r) || num.isNaN(n))
		return num.firstNaN(r, n);
	if (num.isZero(n))
		return num.integer(1);
	if (num.less(r, minusOne))
		return num.invalid();
	if (num.equal(r, minusOne))
		return num.less(zero, n) ? zero : num.divideByZero();
	if (num.isZero(r))
		return num.isInf(n) ? num.invalid() : num.integer(1);
	if (num.isInf(r))
	{
		if (num.less(r, zero))
			return num.invalid();
		return num.less(zero, n) ? num.infinity(false) : zero;
	}
	if (num.isInf(n))
	{
		// 1 + r is above one for a positive rate and below it for a negative one
		bool grows = num.less(zero, r) == num.less(zero, n);
		return grows ? num.infinity(false) : zero;
	}
	return num.compoundValue(r, n);
}

template <class Num, class T>
T annuity(Num& num, T r, T n)
{
	const T zero = num.integer(0);
	const T minusOne = num.integer(-1);

	if (num.isNaN(r) || num.isNaN(n))
		return num.firstNaN(r, n);
	if (num.isZero(n))
		return zero;
	if (num.less(r, minusOne))
		return num.invalid();
	if (num.isZero(r))
		return n;
	if (num.equal(r, minusOne))
		return num.less(zero, n) ? num.divideByZero() : minusOne;
	if (num.isInf(r))
	{
		if (num.less(r, zero))
			return num.invalid();
		return num.less(zero, n) ? zero : num.infinity(true);
	}
	if (num.isInf(n))
	{
		const bool forward = num.less(zero, n);
		if (num.less(zero, r))
			return forward ? num.reciprocal(r) : num.infinity(true);
		return forward ? num.infinity(false) : num.reciprocal(r);
	}
	return num.annuityValue(r, n);
}

}

#endif
