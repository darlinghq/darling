/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// The options object of vImage's vector encoder. macOS exports these functions, but no public header declares them;
// callers bring their own declarations, so there is none in vImage.h either.
//
// QUIRK: the object is a zero-filled 16-byte heap block; setting the quantization stores the integer at its start and
// leaves the rest alone; freeing NULL does nothing. Evidence: black-box observation, tier 2, macOS 15.8.4 arm64 and
// x86_64. Values from 0 to 1000 were observed, which does not tell the width of the stored integer; int is our choice.
// Neither setter nor free returned a meaningful value, so both are void.
// Test: tests/src/vimage_encode_vector_options.c (testCreate, testSetQuantization, testFree).

#include <stdlib.h>

#define VECTOR_OPTIONS_EXPORT __attribute__((visibility("default")))

typedef struct {
    int quantization;
    unsigned char unused[12]; // zero in every observation
} vImageEncodeVectorOptions;

_Static_assert(sizeof(vImageEncodeVectorOptions) == 16, "the size observed on macOS");

VECTOR_OPTIONS_EXPORT vImageEncodeVectorOptions *vImageEncodeVectorOptionsCreate(void);
VECTOR_OPTIONS_EXPORT void vImageEncodeVectorOptionsSetQuantization(vImageEncodeVectorOptions *options, int quantization);
VECTOR_OPTIONS_EXPORT void vImageEncodeVectorOptionsFree(vImageEncodeVectorOptions *options);

vImageEncodeVectorOptions *vImageEncodeVectorOptionsCreate(void) {
    return calloc(1, sizeof(vImageEncodeVectorOptions));
}

void vImageEncodeVectorOptionsSetQuantization(vImageEncodeVectorOptions *options, int quantization) {
    options->quantization = quantization;
}

void vImageEncodeVectorOptionsFree(vImageEncodeVectorOptions *options) {
    free(options);
}
