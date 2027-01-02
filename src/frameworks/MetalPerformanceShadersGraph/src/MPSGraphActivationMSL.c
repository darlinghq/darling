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

// The per-element formulas of MPSGraphActivationOps (see MPSGraphMSL.h for how an entry is read).
// The gradient kernels take the incoming gradient a, the forward input b and, for leaky ReLU, the
// slope c. softMax is built from reductions and arithmetic operations instead.

#include "MPSGraphMSL.h"

#define FLOAT_ONLY(name, arity, f) { name, arity, MPSGraphResultSame, 0, 0, f, NULL, NULL, NULL }

const MPSGraphElementwiseOp MPSGraphActivationElementwiseOps[] = {
    { "reLU", 1, MPSGraphResultSame, 0, 0, "fmax(a, CT(0))", "max(a, CT(0))", "a", NULL },
    { "reLUGradient", 2, MPSGraphResultSame, 0, 0, "(b > CT(0) ? a : CT(0))", "(b > CT(0) ? a : CT(0))",
      "(b > CT(0) ? a : CT(0))", NULL },
    FLOAT_ONLY("leakyReLU", 2, "(a > CT(0) ? a : a * b)"),
    FLOAT_ONLY("leakyReLUGradient", 3, "(b > CT(0) ? a : a * c)"),
    FLOAT_ONLY("sigmoid", 1, "1.0f / (1.0f + exp(-a))"),
    // s(1 - s) written with exp(-|x|), which neither overflows nor cancels
    FLOAT_ONLY("sigmoidGradient", 2, "a * exp(-fabs(b)) / ((1.0f + exp(-fabs(b))) * (1.0f + exp(-fabs(b))))"),
    { NULL, 0, 0, 0, 0, NULL, NULL, NULL, NULL },
};
