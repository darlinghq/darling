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
#include "MPSGraphImageMSL.h"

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
    // image operations: floating-point types, and every type for padding
    // (not bfloat16: mslc has no bfloat type yet)
    for (size_t i = 0; i < 2; i++) {
        uint32_t type = types[i].type;
        const char *tn = types[i].name;
#define EMIT(prefix, index, source) do { snprintf(name, sizeof(name), prefix "_%u_%s", (unsigned)(index), tn); \
                                         emit(dir, name, source); } while (0)
        for (uint32_t m = 0; m <= MPSGraphConvWeightsGradient; m++)
            EMIT("conv", m, MPSGraphMSLConvolution(m, type));
        for (uint32_t m = 0; m < MPSGraphPoolModeCount; m++)
            EMIT("pool", m, MPSGraphMSLPool(m, type));
        for (uint32_t m = 0; m < MPSGraphMomentModeCount; m++)
            EMIT("moment", m, MPSGraphMSLMoment(m, type));
        for (int m = 0; m < 2; m++)
            EMIT("normalize", m, MPSGraphMSLNormalize(m, type));
        for (uint32_t m = 0; m < MPSGraphAxisModeCount; m++)
            EMIT("axis", m, MPSGraphMSLAxis(m, type));
        EMIT("sample", 0, MPSGraphMSLSample(type, MPSGraphDTFloat32));
        EMIT("stencil", 0, MPSGraphMSLStencil(type));
        EMIT("pad", 0, MPSGraphMSLPad(type));
#undef EMIT
    }
    for (size_t i = 0; i < NTYPES; i++) {
        snprintf(name, sizeof(name), "pad_%s", types[i].name);
        emit(dir, name, MPSGraphMSLPad(types[i].type));
    }
    fprintf(stderr, "%d kernel sources\n", written);
    return 0;
}
