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

#ifndef _CC_FP_H
#define _CC_FP_H

#include <math.h>
#include <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// The 80-bit extended format (extended80 of MacTypes.h): the 68k and AIFF form of a number, the ten bytes of a sign and 15 bit
// exponent and the 64 bit significand with its integer bit explicit, as big-endian 16 bit words in memory.
void dtox80(const double* x, extended80* x80);
double x80tod(const extended80* x80);
void ldtox80(const long double* x, extended80* x80);
void x80told(const extended80* x80, long double* x);

// The constant pi: the closest number to the ratio of a circle's circumference to its diameter in double_t.
extern const double_t pi;
#if !__LP64__
#if defined(__GNUC__) && !defined(__clang__)
// GCC reserves scalbl for its long-double builtin.
double __darling_scalbl(double x, double n) __asm__("_scalbl");
#define scalbl __darling_scalbl
#else
double scalbl(double x, double n);
#endif
#endif

// The relation of two numbers, as relation and relationl return it. A NaN on either side makes it UNORDERED.
typedef short relop;
enum {
	GREATERTHAN = ((relop) 0),
	LESSTHAN,
	EQUALTO,
	UNORDERED
};

relop relation(double_t x, double_t y);
relop relationl(long double x, long double y);

// The financial functions: compound(r, n) is (1 + r) to the power n and annuity(r, n) is (1 - (1 + r) to the power -n) / r,
// both more accurate for a small rate than the expressions in pow.
double_t compound(double_t rate, double_t periods);
double_t annuity(double_t rate, double_t periods);

// The pseudorandom number generator of MathLib: x is an integer-valued number of 1 to 2^31 - 2, it is replaced with
// (7^5 * x) mod (2^31 - 1), and that is also the result.
double_t randomx(double_t* x);

// The binary to decimal conversions of MathLib. A decimal record holds a number as a string of significant digits
// and a power of ten: the value is the digits times 10 to the exp. An infinity is the digit string "I" and a NaN
// the string "N" followed by four hexadecimal digits that carry the NaN's code.

#define SIGDIGLEN 36        // the digits a decimal record holds
#define DECSTROUTLEN 80     // the room dec2str needs for its string
#define FLOATDECIMAL ((char) 0)
#define FIXEDDECIMAL ((char) 1)

struct decimal {
	char sgn;               // 0 for +, 1 for -
	char unused;
	short exp;              // the power of ten
	struct {
		unsigned char length;
		unsigned char text[SIGDIGLEN];  // the significant digits
		unsigned char unused;
	} sig;
};
typedef struct decimal decimal;

struct decform {
	char style;             // FLOATDECIMAL: digits is the count of significant digits. FIXEDDECIMAL: digits after the point
	char unused;
	short digits;
};
typedef struct decform decform;

void num2dec(const decform* f, double x, decimal* d);
double dec2num(const decimal* d);
void num2decl(const decform* f, long double x, decimal* d);
long double dec2numl(const decimal* d);
void dec2str(const decform* f, const decimal* d, char* s);
void str2dec(const char* s, short* ix, decimal* d, short* vp);
float dec2f(const decimal* d);
short dec2s(const decimal* d);
long dec2l(const decimal* d);

#ifdef __cplusplus
}
#endif

#endif
