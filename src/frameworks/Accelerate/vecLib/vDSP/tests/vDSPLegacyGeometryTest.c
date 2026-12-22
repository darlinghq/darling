/*
 This file is part of Darling.
 Copyright (C) 2026 Lubos Dolezel
 SPDX-License-Identifier: GPL-3.0-or-later
*/

#include <assert.h>
#include <stdio.h>
#include <vDSP/vDSP.h>

int main(void)
{
    const float x[] = {3, 0, 5};
    const float y[] = {4, 12};
    float result[] = {0, 99, 0};
    vDSP_vdist(x, 2, y, 1, result, 2, 2);
    assert(result[0] == 5 && result[1] == 99 && result[2] == 13);

    const double xd[] = {3, 5};
    const double yd[] = {4, 12};
    double resultd[] = {0, 0};
    vDSP_vdistD(xd, 1, yd, 1, resultd, 1, 2);
    assert(resultd[0] == 5 && resultd[1] == 13);

    const float x0[] = {10, 11}, x1[] = {13, 16};
    const float y0[] = {20, 21}, y1[] = {24, 33};
    vDSP_vpythg(x0, 1, y0, 1, x1, 1, y1, 1, result, 2, 2);
    assert(result[0] == 5 && result[1] == 99 && result[2] == 13);

    const double x0d[] = {10, 11}, x1d[] = {13, 16};
    const double y0d[] = {20, 21}, y1d[] = {24, 33};
    vDSP_vpythgD(x0d, 1, y0d, 1, x1d, 1, y1d, 1, resultd, 1, 2);
    assert(resultd[0] == 5 && resultd[1] == 13);

    const float knots[] = {2, 10, 18, 30};
    const float positions[] = {0.25f, 99, 2.5f};
    vDSP_vlint(knots, positions, 2, result, 2, 2, 4);
    assert(result[0] == 4 && result[1] == 99 && result[2] == 24);

    const double knotsd[] = {2, 10, 18, 30};
    const double positionsd[] = {1, 1.5};
    vDSP_vlintD(knotsd, positionsd, 1, resultd, 1, 2, 4);
    assert(resultd[0] == 10 && resultd[1] == 14);
    puts("PASS vDSP vector geometry and lookup interpolation");
    return 0;
}
