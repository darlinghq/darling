/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include "SPArchitecture.h"

#include <stdio.h>

#define X64 SPArchX86_64
#define ARM SPArchARM64
#define X32 SPArchI386
#define P32 SPArchPowerPC
#define ALL (X64 | ARM | X32 | P32)
#define NONE SPArchNone

int main(void)
{
    static const struct {
        unsigned pane;
        SPArchitecture running;
        unsigned application;
        SPArchitecture native64;
        unsigned runnable;
        SPArchitecture expected;
    } cases[] = {
        { X64,               X64, ALL,           X64, ALL,        X64 },
        { X32,               X64, ALL,           X64, ALL,        X32 },
        { P32,               X64, ALL,           X64, ALL,        P32 },
        { P32,               X64, ALL,           X64, ALL ^ P32,  NONE },
        { P32,               X64, ALL ^ P32,     X64, ALL,        NONE },
        { X32,               X64, X64 | P32,     X64, ALL,        NONE },
        { X32,               X64, ALL,           X64, ALL ^ X32,  NONE },
        { X64,               X32, ALL,           X64, ALL,        X64 },
        { X64,               P32, ALL,           X64, ALL,        X64 },
        { ARM,               P32, ALL,           ARM, ALL,        ARM },
        { ARM,               X64, ALL,           X64, ALL,        ARM },
        { ARM,               X64, ALL,           X64, ALL ^ ARM,  NONE },
        { ARM,               X64, X64 | P32,     X64, ALL,        NONE },
        { X64 | X32,         X32, ALL,           X64, ALL,        X32 },
        { X64 | P32,         P32, ALL,           X64, ALL,        P32 },
        { X64 | ARM | X32,   P32, ALL,           X64, ALL,        X64 },
        { X64 | ARM | X32,   P32, ALL,           ARM, ALL,        ARM },
        { X64 | ARM,         P32, ALL ^ X64,     X64, ALL,        ARM },
        { X64 | ARM,         P32, ALL,           ARM, ALL ^ ARM,  X64 },
        { ARM | X32 | P32,   X64, ALL,           X64, ALL ^ ARM,  X32 },
        { ARM | X32 | P32,   X64, ALL ^ X32,     X64, ALL ^ ARM,  P32 },
        { X64 | X32 | P32,   ARM, ALL,           ARM, X32 | P32,  X32 },
        { X64 | X32 | P32,   ARM, ALL,           ARM, ARM,        NONE },
        { ALL,               ARM, ALL,           ARM, ARM,        ARM },
        { NONE,              X64, ALL,           X64, ALL,        NONE },
        { X64 | ARM | X32,   P32, P32,           X64, ALL,        NONE },
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        SPArchitecture actual = SPChoosePaneArchitecture(cases[i].pane, cases[i].running,
            cases[i].application, cases[i].native64, cases[i].runnable);
        if (actual != cases[i].expected) {
            fprintf(stderr, "case %u expected %d, got %d\n", i + 1, cases[i].expected, actual);
            return 1;
        }
    }
    printf("Passed %zu architecture choices\n", sizeof(cases) / sizeof(cases[0]));
    return 0;
}
