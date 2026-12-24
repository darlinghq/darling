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

// The elementwise operations of MPSGraphArithmeticOps as MSL expressions (see MPSGraphMSL.h for
// how an entry is read). a, b and c are the operands in the compute type CT of the type-source
// input, ST is that input's storage type. Results follow the documented contracts: comparisons,
// logical operations and the is* predicates give bool, divisionNoNaN and floorModulo on floats give
// 0 for a zero divisor (floorModulo on integers: see mpsgraph_floormod), the NaN-propagating minimum/maximum give NaN when either operand is NaN while the
// plain ones return the other operand, and rint rounds halfway cases to even.

#include "MPSGraphMSL.h"

#define UNARY(name, f, s, u, b) { name, 1, MPSGraphResultSame, 0, 0, f, s, u, b }
#define UNARY_FLOAT(name, f) UNARY(name, f, NULL, NULL, NULL)
#define PREDICATE(name, f, s, u, b) { name, 1, MPSGraphResultBool, 0, 0, f, s, u, b }
#define BINARY(name, f, s, u, b) { name, 2, MPSGraphResultSame, 0, 0, f, s, u, b }
#define COMPARE(name, f, s, u, b) { name, 2, MPSGraphResultBool, 0, 0, f, s, u, b }
#define LOGICAL(name, e) { name, 2, MPSGraphResultBool, 0, 3, e, e, e, e }

const MPSGraphElementwiseOp MPSGraphArithmeticElementwiseOps[] = {
    UNARY("identity", "a", "a", "a", "a"),
    UNARY_FLOAT("exponent", "exp(a)"),
    UNARY_FLOAT("exponentBase2", "exp2(a)"),
    UNARY_FLOAT("exponentBase10", "exp10(a)"),
    UNARY_FLOAT("logarithm", "log(a)"),
    UNARY_FLOAT("logarithmBase2", "log2(a)"),
    UNARY_FLOAT("logarithmBase10", "log10(a)"),
    UNARY("square", "a * a", "a * a", "a * a", NULL),
    UNARY_FLOAT("squareRoot", "sqrt(a)"),
    UNARY_FLOAT("reciprocalSquareRoot", "rsqrt(a)"),
    UNARY_FLOAT("reciprocal", "1.0f / a"),
    UNARY("absolute", "fabs(a)", "abs(a)", "a", "a"),
    UNARY("absoluteSquare", "a * a", "a * a", "a * a", NULL),
    UNARY("negative", "-a", "-a", "CT(0) - a", NULL),
    UNARY("sign", "sign(a)", "CT(a > CT(0)) - CT(a < CT(0))", "CT(a > CT(0))", "a"),
    PREDICATE("signbit", "signbit(a)", "a < CT(0)", "false", "false"),
    UNARY("ceil", "ceil(a)", "a", "a", NULL),
    UNARY("floor", "floor(a)", "a", "a", NULL),
    UNARY("round", "round(a)", "a", "a", NULL),
    UNARY("rint", "rint(a)", "a", "a", NULL),
    UNARY("truncate", "trunc(a)", "a", "a", NULL),
    UNARY_FLOAT("sin", "sin(a)"),
    UNARY_FLOAT("cos", "cos(a)"),
    UNARY_FLOAT("tan", "tan(a)"),
    UNARY_FLOAT("sinh", "sinh(a)"),
    UNARY_FLOAT("cosh", "cosh(a)"),
    UNARY_FLOAT("tanh", "tanh(a)"),
    UNARY_FLOAT("asin", "asin(a)"),
    UNARY_FLOAT("acos", "acos(a)"),
    UNARY_FLOAT("atan", "atan(a)"),
    UNARY_FLOAT("asinh", "asinh(a)"),
    UNARY_FLOAT("acosh", "acosh(a)"),
    UNARY_FLOAT("atanh", "atanh(a)"),
    UNARY_FLOAT("erf", "mpsgraph_erf(a)"),
    { "not", 1, MPSGraphResultBool, 0, 1, "!a", "!a", "!a", "!a" },
    PREDICATE("isInfinite", "isinf(a)", "false", "false", "false"),
    PREDICATE("isFinite", "isfinite(a)", "true", "true", "true"),
    PREDICATE("isNaN", "isnan(a)", "false", "false", "false"),
    UNARY("bitwiseNOT", NULL, "~a", "~a", NULL),
    UNARY("bitwisePopulationCount", NULL, "CT(popcount(ST(a)))", "CT(popcount(ST(a)))", NULL),

    BINARY("addition", "a + b", "a + b", "a + b", NULL),
    BINARY("subtraction", "a - b", "a - b", "a - b", NULL),
    BINARY("multiplication", "a * b", "a * b", "a * b", NULL),
    BINARY("division", "a / b", "a / b", "a / b", NULL),
    BINARY("divisionNoNaN", "(b == CT(0) ? CT(0) : a / b)", "(b == CT(0) ? CT(0) : a / b)",
           "(b == CT(0) ? CT(0) : a / b)", NULL),
    BINARY("modulo", "fmod(a, b)", "(b == CT(0) ? CT(0) : a % b)", "(b == CT(0) ? CT(0) : a % b)", NULL),
    BINARY("floorModulo", "(b == CT(0) ? CT(0) : a - b * floor(a / b))", "mpsgraph_floormod(a, b)",
           "mpsgraph_floormod(a, b)", NULL),
    BINARY("power", "mpsgraph_pow(a, b)", "mpsgraph_ipow(a, b)", "mpsgraph_ipow(a, b)", NULL),
    BINARY("minimum", "fmin(a, b)", "min(a, b)", "min(a, b)", "(a && b)"),
    BINARY("maximum", "fmax(a, b)", "max(a, b)", "max(a, b)", "(a || b)"),
    BINARY("minimumWithNaNPropagation", "((isnan(a) || isnan(b)) ? (a + b) : fmin(a, b))", "min(a, b)",
           "min(a, b)", "(a && b)"),
    BINARY("maximumWithNaNPropagation", "((isnan(a) || isnan(b)) ? (a + b) : fmax(a, b))", "max(a, b)",
           "max(a, b)", "(a || b)"),
    COMPARE("equal", "a == b", "a == b", "a == b", "a == b"),
    COMPARE("notEqual", "a != b", "a != b", "a != b", "a != b"),
    COMPARE("lessThan", "a < b", "a < b", "a < b", "(!a && b)"),
    COMPARE("lessThanOrEqualTo", "a <= b", "a <= b", "a <= b", "(!a || b)"),
    COMPARE("greaterThan", "a > b", "a > b", "a > b", "(a && !b)"),
    COMPARE("greaterThanOrEqualTo", "a >= b", "a >= b", "a >= b", "(a || !b)"),
    LOGICAL("logicalAND", "(a && b)"),
    LOGICAL("logicalOR", "(a || b)"),
    LOGICAL("logicalNAND", "!(a && b)"),
    LOGICAL("logicalNOR", "!(a || b)"),
    LOGICAL("logicalXOR", "(a != b)"),
    LOGICAL("logicalXNOR", "(a == b)"),
    BINARY("atan2", "atan2(a, b)", NULL, NULL, NULL),
    BINARY("bitwiseAND", NULL, "a & b", "a & b", NULL),
    BINARY("bitwiseOR", NULL, "a | b", "a | b", NULL),
    BINARY("bitwiseXOR", NULL, "a ^ b", "a ^ b", NULL),
    BINARY("bitwiseLeftShift", NULL, "a << b", "a << b", NULL),
    BINARY("bitwiseRightShift", NULL, "a >> b", "a >> b", NULL),

    // select's result has the type of its true operand, so that operand is the type source; the
    // predicate is read as bool
    { "select", 3, MPSGraphResultSame, 1, 1, "a ? b : c", "a ? b : c", "a ? b : c", "a ? b : c" },
    { "clamp", 3, MPSGraphResultSame, 0, 0, "fmin(fmax(a, b), c)", "min(max(a, b), c)", "min(max(a, b), c)", NULL },

    { NULL, 0, 0, 0, 0, NULL, NULL, NULL, NULL },
};
