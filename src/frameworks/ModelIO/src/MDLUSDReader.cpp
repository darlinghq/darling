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

// Reads the meshes of a USD file (usda, usdc or usdz) with TinyUSDZ, for MDLAsset.
//
// Each mesh prim becomes one object with indexed triangle data. The mesh's polygons are triangulated as fans, and one
// vertex is made for each distinct combination of point, normal and texture coordinate, so that face-varying normals and
// texture coordinates (the usual way a DCC tool writes them) end up in a plain indexed vertex buffer.

#include "MDLUSDReader.h"

#include "next/layer/property-index.hh"
#include "next/load-usd.hh"
#include "next/stage/stage.hh"
#include "next/types/value.hh"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

using namespace lightusd::next;

namespace {

struct Object
{
    std::string name;
    int parent = -1;
    bool isMesh = false;
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> texcoords;
    std::vector<uint32_t> indices;
    std::string submeshName;
    MDLUSDSubmeshData submesh = {};
    MDLUSDObjectData data = {};
};

}

struct MDLUSDScene
{
    std::vector<std::unique_ptr<Object>> objects;
};

namespace {

// How a primvar's values map to the corners of the faces
enum class Interpolation { Constant, Uniform, Vertex, FaceVarying };

Interpolation InterpolationOf(const UsdPrim& prim, const std::string& property, Interpolation fallback)
{
    const PropMeta* meta = prim.GetPropertyMeta(property);
    if (meta == nullptr || !(meta->authored & PropMeta::kInterpolation))
        return fallback;
    if (meta->interpolation == "constant")
        return Interpolation::Constant;
    if (meta->interpolation == "uniform")
        return Interpolation::Uniform;
    if (meta->interpolation == "faceVarying")
        return Interpolation::FaceVarying;
    // "varying" and "vertex" both address the points of a mesh
    return Interpolation::Vertex;
}

// The index into a primvar's values for one corner of a face
int64_t ValueIndex(Interpolation interpolation, size_t corner, size_t face, int32_t point)
{
    switch (interpolation)
    {
        case Interpolation::Constant: return 0;
        case Interpolation::Uniform: return (int64_t) face;
        case Interpolation::Vertex: return point;
        case Interpolation::FaceVarying: return (int64_t) corner;
    }
    return 0;
}

struct Primvar
{
    std::vector<float> values;
    std::vector<int32_t> indices; // empty when the primvar is not indexed
    Interpolation interpolation = Interpolation::Vertex;
    size_t components = 0;

    bool Valid() const { return components != 0 && !values.empty(); }

    // The element for a corner, or -1 when the data does not reach it
    int64_t Element(size_t corner, size_t face, int32_t point) const
    {
        int64_t index = ValueIndex(interpolation, corner, face, point);
        if (!indices.empty())
        {
            if (index < 0 || (size_t) index >= indices.size())
                return -1;
            index = indices[(size_t) index];
        }
        if (index < 0 || (size_t) (index + 1) * components > values.size())
            return -1;
        return index;
    }
};

bool ReadPrimvar(const UsdPrim& prim, const std::string& name, size_t components, Interpolation fallback, Primvar& out)
{
    const Value* value = prim.GetPropertyValue(name);
    if (value == nullptr)
        return false;
    auto array = value->as_float_array();
    if (!array || array->empty() || array->size() % components != 0)
        return false;
    out.values.assign(array->begin(), array->end());
    out.components = components;
    out.interpolation = InterpolationOf(prim, name, fallback);

    const Value* indices = prim.GetPropertyValue(name + ":indices");
    if (indices != nullptr)
    {
        auto indexArray = indices->as_int_array();
        if (indexArray && !indexArray->empty())
            out.indices.assign(indexArray->begin(), indexArray->end());
    }
    return true;
}

// The texture coordinates are the primvar named st, or else the first one of type texCoord2f
bool ReadTextureCoordinates(const UsdPrim& prim, Primvar& out)
{
    if (ReadPrimvar(prim, "primvars:st", 2, Interpolation::Vertex, out))
        return true;
    for (const std::string& name : prim.GetPropertyNames())
    {
        const bool isPrimvar = name.compare(0, 9, "primvars:") == 0;
        const bool isIndexArray = name.size() > 8 && name.compare(name.size() - 8, 8, ":indices") == 0;
        if (!isPrimvar || isIndexArray)
            continue;
        const Value* value = prim.GetPropertyValue(name);
        if (value != nullptr && value->type_id() == TypeId::Texcoord2f && ReadPrimvar(prim, name, 2, Interpolation::Vertex, out))
            return true;
    }
    return false;
}

bool ReadMesh(const UsdPrim& prim, Object& object, std::string& error)
{
    const Value* pointsValue = prim.GetPropertyValue("points");
    const Value* countsValue = prim.GetPropertyValue("faceVertexCounts");
    const Value* indicesValue = prim.GetPropertyValue("faceVertexIndices");
    if (pointsValue == nullptr || countsValue == nullptr || indicesValue == nullptr)
    {
        error = "a mesh lacks points or topology";
        return false;
    }
    auto points = pointsValue->as_float_array();
    auto counts = countsValue->as_int_array();
    auto faceVertices = indicesValue->as_int_array();
    if (!points || !counts || !faceVertices || points->size() % 3 != 0)
    {
        error = "a mesh has malformed points or topology";
        return false;
    }
    const size_t pointCount = points->size() / 3;

    Primvar normals, texcoords;
    if (!ReadPrimvar(prim, "normals", 3, Interpolation::Vertex, normals))
        ReadPrimvar(prim, "primvars:normals", 3, Interpolation::Vertex, normals);
    ReadTextureCoordinates(prim, texcoords);

    // A vertex is a point plus the normal and texture coordinate of the corner that uses it
    std::map<std::tuple<int32_t, int64_t, int64_t>, uint32_t> vertexIds;
    auto vertexFor = [&](size_t corner, size_t face) -> int64_t {
        int32_t point = (*faceVertices)[corner];
        if (point < 0 || (size_t) point >= pointCount)
            return -1;
        int64_t normal = normals.Valid() ? normals.Element(corner, face, point) : -1;
        int64_t texcoord = texcoords.Valid() ? texcoords.Element(corner, face, point) : -1;
        auto key = std::make_tuple(point, normal, texcoord);
        auto found = vertexIds.find(key);
        if (found != vertexIds.end())
            return found->second;

        uint32_t id = (uint32_t) (object.positions.size() / 3);
        vertexIds.emplace(key, id);
        object.positions.insert(object.positions.end(), points->begin() + 3 * (size_t) point, points->begin() + 3 * (size_t) point + 3);
        if (normals.Valid())
        {
            if (normal >= 0)
                object.normals.insert(object.normals.end(), normals.values.begin() + 3 * normal, normals.values.begin() + 3 * normal + 3);
            else
                object.normals.insert(object.normals.end(), { 0.0f, 0.0f, 0.0f });
        }
        if (texcoords.Valid())
        {
            if (texcoord >= 0)
                object.texcoords.insert(object.texcoords.end(), texcoords.values.begin() + 2 * texcoord, texcoords.values.begin() + 2 * texcoord + 2);
            else
                object.texcoords.insert(object.texcoords.end(), { 0.0f, 0.0f });
        }
        return id;
    };

    size_t corner = 0;
    for (size_t face = 0; face < counts->size(); face++)
    {
        int32_t count = (*counts)[face];
        if (count < 0 || corner + (size_t) count > faceVertices->size())
        {
            error = "a mesh has a face that reaches past its vertex indices";
            return false;
        }
        // A polygon becomes a fan of triangles around its first corner
        for (int32_t i = 1; i + 1 < count; i++)
        {
            int64_t a = vertexFor(corner, face);
            int64_t b = vertexFor(corner + (size_t) i, face);
            int64_t c = vertexFor(corner + (size_t) i + 1, face);
            if (a < 0 || b < 0 || c < 0)
            {
                error = "a mesh has a vertex index outside its points";
                return false;
            }
            object.indices.push_back((uint32_t) a);
            object.indices.push_back((uint32_t) b);
            object.indices.push_back((uint32_t) c);
        }
        corner += (size_t) count;
    }
    return true;
}

bool AddPrim(MDLUSDScene& scene, const UsdPrim& prim, int parent, std::string& error)
{
    std::unique_ptr<Object> object(new Object);
    object->name = prim.GetName();
    object->parent = parent;
    object->isMesh = prim.GetTypeName() == "Mesh";
    if (object->isMesh && !ReadMesh(prim, *object, error))
        return false;

    int index = (int) scene.objects.size();
    scene.objects.push_back(std::move(object));
    for (const UsdPrim& child : prim.GetChildren())
    {
        if (!AddPrim(scene, child, index, error))
            return false;
    }
    return true;
}

void FillObjectData(Object& object)
{
    MDLUSDObjectData& data = object.data;
    data.name = object.name.c_str();
    data.parent = object.parent;
    data.isMesh = object.isMesh ? 1 : 0;
    if (!object.isMesh)
        return;
    data.vertexCount = (uint32_t) (object.positions.size() / 3);
    data.positions = object.positions.data();
    data.normals = object.normals.empty() ? nullptr : object.normals.data();
    data.texcoords = object.texcoords.empty() ? nullptr : object.texcoords.data();
    // All the faces of a mesh form its one submesh
    object.submeshName = object.name;
    object.submesh.name = object.submeshName.c_str();
    object.submesh.indexCount = (uint32_t) object.indices.size();
    object.submesh.indices = object.indices.data();
    data.submeshCount = 1;
    data.submeshes = &object.submesh;
}

void SetError(char* buffer, size_t size, const std::string& message)
{
    if (buffer == nullptr || size == 0)
        return;
    std::strncpy(buffer, message.c_str(), size - 1);
    buffer[size - 1] = 0;
}

}

extern "C" {

MDLUSDScene* MDLUSDSceneCreateFromFile(const char* path, char* errorBuffer, size_t errorBufferSize)
{
    Stage stage;
    std::string warning, error;
    if (!LoadUSD(path, &stage, &warning, &error))
    {
        SetError(errorBuffer, errorBufferSize, error);
        return nullptr;
    }

    std::unique_ptr<MDLUSDScene> scene(new MDLUSDScene);
    for (const UsdPrim& root : stage.GetRootPrims())
    {
        if (!AddPrim(*scene, root, -1, error))
        {
            SetError(errorBuffer, errorBufferSize, error);
            return nullptr;
        }
    }
    for (auto& object : scene->objects)
        FillObjectData(*object);
    return scene.release();
}

uint32_t MDLUSDSceneObjectCount(const MDLUSDScene* scene)
{
    return (uint32_t) scene->objects.size();
}

const MDLUSDObjectData* MDLUSDSceneObjectAtIndex(const MDLUSDScene* scene, uint32_t index)
{
    return index < scene->objects.size() ? &scene->objects[index]->data : nullptr;
}

void MDLUSDSceneDestroy(MDLUSDScene* scene)
{
    delete scene;
}

}
