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
    const float a[] = {1, -100, 4, -100, 7};
    const float b[] = {3, 5, 11};
    const float fraction = 0.25f;
    float distance = -1;
    float blended[] = {0, 99, 0, 99, 0};
    vDSP_distancesq(a, 2, b, 1, &distance, 3);
    vDSP_vintb(a, 2, b, 1, &fraction, blended, 2, 3);
    assert(distance == 21);
    assert(blended[0] == 1.5f && blended[2] == 4.25f && blended[4] == 8);
    assert(blended[1] == 99 && blended[3] == 99);

    const double c[] = {2, 5, 8};
    double d[] = {4, 8, 12};
    const double half = 0.5;
    double squared = -1;
    vDSP_distancesqD(c, 1, d, 1, &squared, 3);
    vDSP_vintbD(c, 1, d, 1, &half, d, 1, 3);
    assert(squared == 29);
    assert(d[0] == 3 && d[1] == 6.5 && d[2] == 10);

    vDSP_distancesq(a, 2, b, 1, &distance, 0);
    assert(distance == 0);
    puts("PASS vDSP distance and interpolation");
    return 0;
}
