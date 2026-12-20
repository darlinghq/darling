/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

// The USD reader's interface. It is plain C, so that the C++ file that uses TinyUSDZ and the Objective-C files can share it.

#ifndef _MDL_USD_READER_H_
#define _MDL_USD_READER_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What the USD reader hands to MDLAsset: one mesh per USD mesh prim, with indexed vertex data.
typedef struct {
    const char *name;
    uint32_t indexCount;
    const uint32_t *indices; // triangles
} MDLUSDSubmeshData;

typedef struct {
    const char *name;
    int parent; // index of the parent entry in the array, or -1 for a top level object; parents come first
    int isMesh; // 0 for a group such as a transform or a scope
    uint32_t vertexCount;
    const float *positions; // vertexCount x 3
    const float *normals; // vertexCount x 3, or NULL
    const float *texcoords; // vertexCount x 2, or NULL
    uint32_t submeshCount;
    const MDLUSDSubmeshData *submeshes;
} MDLUSDObjectData;

typedef struct MDLUSDScene MDLUSDScene;

// Reads a .usd, .usda, .usdc or .usdz file. Returns NULL and an error message on failure.
MDLUSDScene *MDLUSDSceneCreateFromFile(const char *path, char *errorBuffer, size_t errorBufferSize);
uint32_t MDLUSDSceneObjectCount(const MDLUSDScene *scene);
const MDLUSDObjectData *MDLUSDSceneObjectAtIndex(const MDLUSDScene *scene, uint32_t index);
void MDLUSDSceneDestroy(MDLUSDScene *scene);

#ifdef __cplusplus
}
#endif

#endif
