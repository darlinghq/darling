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

// Host-side check of MPSGraph's generated Metal Shading Language.
//
// Writes the source of every kernel variant MPSGraph can generate (each elementwise operation for
// each data type it is defined for, every cast, every reduction, matrix multiplication and the
// coordinate kernel) into a directory, one .metal file each, and prints their names. Feed them to an
// MSL compiler, e.g. Darling's mslc built for the host:
//
//   cc -I ../src -o msl_check msl_check.c ../src/MPSGraph*MSL.c
//   ./msl_check out && for f in out/*.metal; do mslc -V -o "$f.spv" "$f" || echo "FAIL $f"; done
//
// An op category that adds a generator should add its variants here.

#include "MPSGraphMSL.h"
#include "MPSGraphFlowMSL.h"

#include <stdio.h>
#include <stdlib.h>

static const struct { const char *name; uint32_t type; } types[] = {
    { "f32", MPSGraphDTFloat32 }, { "f16", MPSGraphDTFloat16 },
    { "i8", MPSGraphDTInt8 }, { "i16", MPSGraphDTInt16 }, { "i32", MPSGraphDTInt32 }, { "i64", MPSGraphDTInt64 },
    { "u8", MPSGraphDTUInt8 }, { "u16", MPSGraphDTUInt16 }, { "u32", MPSGraphDTUInt32 }, { "u64", MPSGraphDTUInt64 },
    { "bool", MPSGraphDTBool },
};
#define NTYPES (sizeof(types) / sizeof(types[0]))

static int written;

static void emit(const char *dir, const char *name, char *source)
{
    if (source == NULL)
        return;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.metal", dir, name);
    FILE *f = fopen(path, "w");
    if (f == NULL) {
        perror(path);
        exit(1);
    }
    fputs(source, f);
    fclose(f);
    free(source);
    puts(path);
    written++;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output directory>\n", argv[0]);
        return 2;
    }
    const char *dir = argv[1];
    char name[256];

    for (const MPSGraphElementwiseOp *op = MPSGraphArithmeticElementwiseOps; op->name != NULL; op++) {
        for (size_t i = 0; i < NTYPES; i++) {
            uint32_t inputs[3] = { types[i].type, types[i].type, types[i].type };
            if (op->arity == 3 && op->typeSource == 1)
                inputs[0] = MPSGraphDTBool;
            uint32_t out = op->result == MPSGraphResultBool ? MPSGraphDTBool : types[i].type;
            snprintf(name, sizeof(name), "ew_%s_%s", op->name, types[i].name);
            emit(dir, name, MPSGraphMSLElementwise(op, inputs, out));
        }
    }
    for (size_t i = 0; i < NTYPES; i++) {
        for (size_t j = 0; j < NTYPES; j++) {
            snprintf(name, sizeof(name), "copy_%s_%s", types[i].name, types[j].name);
            emit(dir, name, MPSGraphMSLCopy(types[i].type, types[j].type));
        }
        snprintf(name, sizeof(name), "coordinate_%s", types[i].name);
        emit(dir, name, MPSGraphMSLCoordinate(types[i].type));
        for (int op = 0; op < MPSGraphReduceOpCount; op++) {
            uint32_t out = types[i].type;
            if (op == MPSGraphReduceArgMax || op == MPSGraphReduceArgMin)
                out = MPSGraphDTInt32;
            else if (op == MPSGraphReduceAnd || op == MPSGraphReduceOr)
                out = MPSGraphDTBool;
            snprintf(name, sizeof(name), "reduce_%d_%s", op, types[i].name);
            emit(dir, name, MPSGraphMSLReduce((MPSGraphReduceOp)op, types[i].type, out));
        }
        snprintf(name, sizeof(name), "matmul_%s", types[i].name);
        emit(dir, name, MPSGraphMSLMatMul(types[i].type, types[i].type, types[i].type));
    }
    // Fourier transforms, sparse tensors and RNNs
    static const struct { const char *name; uint32_t in, out; } transforms[] = {
        { "f32_c32", MPSGraphDTFloat32, MPSGraphDTComplexFloat32 },
        { "f16_c16", MPSGraphDTFloat16, MPSGraphDTComplexFloat16 },
        { "c32_c32", MPSGraphDTComplexFloat32, MPSGraphDTComplexFloat32 },
        { "c16_c16", MPSGraphDTComplexFloat16, MPSGraphDTComplexFloat16 },
        { "c32_f32", MPSGraphDTComplexFloat32, MPSGraphDTFloat32 },
        { "c16_f16", MPSGraphDTComplexFloat16, MPSGraphDTFloat16 },
    };
    for (size_t i = 0; i < sizeof(transforms) / sizeof(transforms[0]); i++) {
        snprintf(name, sizeof(name), "dft_%s", transforms[i].name);
        emit(dir, name, MPSGraphMSLDFT(transforms[i].in, transforms[i].out));
    }
    emit(dir, "copy_c32_c32", MPSGraphMSLCopy(MPSGraphDTComplexFloat32, MPSGraphDTComplexFloat32));
    emit(dir, "copy_c16_c16", MPSGraphMSLCopy(MPSGraphDTComplexFloat16, MPSGraphDTComplexFloat16));
    for (size_t i = 0; i < NTYPES; i++) {
        snprintf(name, sizeof(name), "sparse_%s", types[i].name);
        emit(dir, name, MPSGraphMSLSparseScatter(types[i].type));
    }
    emit(dir, "rnn_forward", MPSGraphMSLRNNForward());
    emit(dir, "rnn_backward", MPSGraphMSLRNNBackward());
    emit(dir, "rnn_weights", MPSGraphMSLRNNWeights());
    fprintf(stderr, "%d kernel sources\n", written);
    return 0;
}
