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

#import <ModelIO/MDLAsset.h>
#import <ModelIO/MDLMesh.h>
#import <ModelIO/MDLMeshBufferData.h>
#import <ModelIO/MDLMeshBufferDataAllocator.h>
#import "MDLInternal.h"

#include <dlfcn.h>
#include <string.h>

NSString * const MDLAssetLoadingOptionPreserveTopology = @"kMDLAssetPreserveTopology";

// The USD reader is a separate 64-bit library, which this framework loads when it is first needed, in the way that Metal
// loads its shader compiler. The 32-bit slices, and a prefix without the library, have no reader and read no USD files.
#ifdef __LP64__
typedef struct {
    MDLUSDScene *(*create)(const char *path, char *errorBuffer, size_t errorBufferSize);
    uint32_t (*objectCount)(const MDLUSDScene *scene);
    const MDLUSDObjectData *(*objectAtIndex)(const MDLUSDScene *scene, uint32_t index);
    void (*destroy)(MDLUSDScene *scene);
} MDLUSDReaderFunctions;

static const MDLUSDReaderFunctions *USDReader(void)
{
    static MDLUSDReaderFunctions functions;
    static BOOL available;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
#ifdef __LP64__
        void *library = dlopen("/usr/lib/darling/libmdlusd.dylib", RTLD_LAZY | RTLD_LOCAL);
        if (library != NULL)
        {
            functions.create = dlsym(library, "MDLUSDSceneCreateFromFile");
            functions.objectCount = dlsym(library, "MDLUSDSceneObjectCount");
            functions.objectAtIndex = dlsym(library, "MDLUSDSceneObjectAtIndex");
            functions.destroy = dlsym(library, "MDLUSDSceneDestroy");
            available = functions.create && functions.objectCount && functions.objectAtIndex && functions.destroy;
        }
#endif
    });
    return available ? &functions : NULL;
}

@implementation MDLAsset {
    NSURL *_URL;
    NSMutableArray<MDLObject *> *_objects;
    id<MDLMeshBufferAllocator> _allocator;
}

+ (BOOL)canImportFileExtension:(NSString *)extension
{
    if (USDReader() == NULL)
        return NO;
    NSString *lowercase = extension.lowercaseString;
    return [lowercase isEqualToString:@"usd"] || [lowercase isEqualToString:@"usda"] ||
        [lowercase isEqualToString:@"usdc"] || [lowercase isEqualToString:@"usdz"];
}

- (instancetype)initWithBufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator
{
    if ((self = [super init]))
    {
        _objects = [[NSMutableArray alloc] init];
        _allocator = bufferAllocator != nil ? [bufferAllocator retain] : [[MDLMeshBufferDataAllocator alloc] init];
    }
    return self;
}

- (instancetype)init
{
    return [self initWithBufferAllocator:nil];
}

// The mesh of one USD mesh prim, in ModelIO's default layout: position, normal and texture coordinate interleaved
// in one buffer, each present only when the file has the data.
- (MDLMesh *)meshFromObjectData:(const MDLUSDObjectData *)data
{
    NSUInteger offset = 0;
    NSUInteger positionOffset = offset;
    offset += 12;
    NSUInteger normalOffset = offset;
    if (data->normals != NULL)
        offset += 12;
    NSUInteger textureCoordinateOffset = offset;
    if (data->texcoords != NULL)
        offset += 8;
    NSUInteger stride = offset;

    NSMutableData *vertices = [NSMutableData dataWithLength:stride * data->vertexCount];
    char *bytes = vertices.mutableBytes;
    for (uint32_t i = 0; i < data->vertexCount; i++)
    {
        memcpy(bytes + i * stride + positionOffset, data->positions + 3 * (size_t) i, 12);
        if (data->normals != NULL)
            memcpy(bytes + i * stride + normalOffset, data->normals + 3 * (size_t) i, 12);
        if (data->texcoords != NULL)
            memcpy(bytes + i * stride + textureCoordinateOffset, data->texcoords + 2 * (size_t) i, 8);
    }

    MDLVertexDescriptor *descriptor = [[[MDLVertexDescriptor alloc] init] autorelease];
    MDLVertexAttribute *attribute = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
        format:MDLVertexFormatFloat3 offset:positionOffset bufferIndex:0];
    [descriptor addOrReplaceAttribute:attribute];
    [attribute release];
    if (data->normals != NULL)
    {
        attribute = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeNormal
            format:MDLVertexFormatFloat3 offset:normalOffset bufferIndex:0];
        [descriptor addOrReplaceAttribute:attribute];
        [attribute release];
    }
    if (data->texcoords != NULL)
    {
        attribute = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeTextureCoordinate
            format:MDLVertexFormatFloat2 offset:textureCoordinateOffset bufferIndex:0];
        [descriptor addOrReplaceAttribute:attribute];
        [attribute release];
    }
    descriptor.layouts[0].stride = stride;

    id<MDLMeshBuffer> vertexBuffer = [_allocator newBufferWithData:vertices type:MDLMeshBufferTypeVertex];

    NSMutableArray<MDLSubmesh *> *submeshes = [NSMutableArray array];
    for (uint32_t s = 0; s < data->submeshCount; s++)
    {
        const MDLUSDSubmeshData *submeshData = &data->submeshes[s];
        NSData *indices = [NSData dataWithBytes:submeshData->indices length:sizeof(uint32_t) * submeshData->indexCount];
        id<MDLMeshBuffer> indexBuffer = [_allocator newBufferWithData:indices type:MDLMeshBufferTypeIndex];
        MDLSubmesh *submesh = [[MDLSubmesh alloc] initWithName:[NSString stringWithUTF8String:submeshData->name]
                                                   indexBuffer:indexBuffer
                                                    indexCount:submeshData->indexCount
                                                     indexType:MDLIndexBitDepthUInt32
                                                  geometryType:MDLGeometryTypeTriangles
                                                      material:nil];
        [submeshes addObject:submesh];
        [submesh release];
        [indexBuffer release];
    }

    MDLMesh *mesh = [[[MDLMesh alloc] initWithVertexBuffer:vertexBuffer
                                               vertexCount:data->vertexCount
                                                descriptor:descriptor
                                                 submeshes:submeshes] autorelease];
    [vertexBuffer release];
    return mesh;
}

- (instancetype)initWithURL:(NSURL *)URL
           vertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor
            bufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator
{
    self = [self initWithBufferAllocator:bufferAllocator];
    if (self == nil)
        return nil;

    if (!URL.isFileURL || ![MDLAsset canImportFileExtension:URL.pathExtension])
    {
        [self release];
        return nil;
    }

    const MDLUSDReaderFunctions *reader = USDReader();
    char error[256] = "";
    MDLUSDScene *scene = reader->create(URL.fileSystemRepresentation, error, sizeof error);
    if (scene == NULL)
    {
        [self release];
        return nil;
    }

    _URL = [URL copy];

    // Parents come before their children in the scene, so each object finds its parent already made
    uint32_t count = reader->objectCount(scene);
    NSMutableArray<MDLObject *> *made = [NSMutableArray arrayWithCapacity:count];
    for (uint32_t i = 0; i < count; i++)
    {
        const MDLUSDObjectData *data = reader->objectAtIndex(scene, i);
        MDLObject *object;
        if (data->isMesh)
        {
            MDLMesh *mesh = [self meshFromObjectData:data];
            if (vertexDescriptor != nil)
                mesh.vertexDescriptor = vertexDescriptor;
            object = mesh;
        }
        else
        {
            object = [[[MDLObject alloc] init] autorelease];
        }
        object.name = [NSString stringWithUTF8String:data->name];
        [made addObject:object];

        if (data->parent >= 0 && (NSUInteger) data->parent < i)
            [made[data->parent] addChild:object];
        else
            [_objects addObject:object];
    }
    reader->destroy(scene);
    return self;
}

- (void)dealloc
{
    [_URL release];
    [_objects release];
    [_allocator release];
    [super dealloc];
}

- (NSURL *)URL
{
    return _URL;
}

- (NSUInteger)count
{
    return _objects.count;
}

- (void)addObject:(MDLObject *)object
{
    if (object != nil)
        [_objects addObject:object];
}

- (MDLObject *)objectAtIndex:(NSUInteger)index
{
    return _objects[index];
}

- (MDLObject *)objectAtIndexedSubscript:(NSUInteger)index
{
    return _objects[index];
}

static void CollectObjects(MDLObject *object, Class objectClass, NSMutableArray *result)
{
    if ([object isKindOfClass:objectClass])
        [result addObject:object];
    for (MDLObject *child in object.children)
        CollectObjects(child, objectClass, result);
}

- (NSArray<MDLObject *> *)childObjectsOfClass:(Class)objectClass
{
    NSMutableArray *result = [NSMutableArray array];
    for (MDLObject *object in _objects)
        CollectObjects(object, objectClass, result);
    return result;
}

- (void)loadTextures
{
    // The meshes read here carry no materials, so there are no textures to load
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    return [_objects countByEnumeratingWithState:state objects:buffer count:len];
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLAsset

MDL_STUB_FORWARDING

@end

#endif
