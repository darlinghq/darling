// Copyright (C) 2026 Darling Developers
//
// The layout read here is the keyed archive of a .scn file: a property list with $archiver, $version,
// $top, and $objects, where every object reference is a unique-identifier value (UID) indexing $objects,
// containers keep their members under NS.objects, and vectors are stored as raw little-endian floats
// (position, scale, orientation and rotation of a node, the color of a light).
//
// Only the data of the scene graph is restored: nodes with their names and transforms, geometry sources
// and elements as bytes, materials with their colors and numbers, lights and cameras. Nothing is rendered.

#import "SCNSceneArchive.h"
#import <SceneKit/SceneKit.h>

typedef const struct __CFKeyedArchiverUID *SCNArchiveUIDRef;
extern CFTypeID _CFKeyedArchiverUIDGetTypeID(void);
extern uint32_t _CFKeyedArchiverUIDGetValue(SCNArchiveUIDRef uid);

// Recursion depth is bounded by the nesting of the archive; a hostile file must not exhaust the stack.
static const NSUInteger SCNArchiveMaxNesting = 256;

@implementation SCNSceneArchive

+ (SCNScene *)sceneFromArchiveData:(NSData *)data error:(NSError **)error
{
    SCNSceneArchive *archive = [[[self alloc] init] autorelease];
    NSString *failure = nil;
    SCNScene *scene = [archive sceneFromData:data failure:&failure];
    if (!scene && error) {
        *error = [NSError errorWithDomain:SCNErrorDomain
                                     code:SCNSceneSourceStatusError
                                 userInfo:[NSDictionary dictionaryWithObject:failure forKey:NSLocalizedDescriptionKey]];
    }
    return scene;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _decoded = [[NSMutableDictionary alloc] init];
        _inProgress = [[NSMutableSet alloc] init];
        _skippedClasses = [[NSMutableDictionary alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_objects release];
    [_decoded release];
    [_inProgress release];
    [_skippedClasses release];
    [super dealloc];
}

#pragma mark - Archive access

- (NSNumber *)indexOfReference:(id)reference
{
    if (!reference || CFGetTypeID((CFTypeRef)reference) != _CFKeyedArchiverUIDGetTypeID())
        return nil;
    uint32_t index = _CFKeyedArchiverUIDGetValue((SCNArchiveUIDRef)reference);
    // Index 0 is the $null placeholder.
    return index > 0 && index < [_objects count] ? [NSNumber numberWithUnsignedInt:index] : nil;
}

- (id)objectForReference:(id)reference
{
    NSNumber *index = [self indexOfReference:reference];
    return index ? [_objects objectAtIndex:[index unsignedIntegerValue]] : nil;
}

- (NSString *)classNameOfRecord:(NSDictionary *)record
{
    NSDictionary *classRecord = [self objectForReference:[record objectForKey:@"$class"]];
    NSString *name = [classRecord isKindOfClass:[NSDictionary class]] ? [classRecord objectForKey:@"$classname"] : nil;
    return [name isKindOfClass:[NSString class]] ? name : nil;
}

- (void)noteSkippedClass:(NSString *)className
{
    NSNumber *count = [_skippedClasses objectForKey:className];
    [_skippedClasses setObject:[NSNumber numberWithInteger:[count integerValue] + 1] forKey:className];
}

// The record behind a reference, if it is an object of one of the given classes. Any other class is
// remembered as skipped.
- (NSDictionary *)recordForReference:(id)reference classes:(NSArray *)classNames
{
    NSDictionary *record = [self objectForReference:reference];
    if (![record isKindOfClass:[NSDictionary class]])
        return nil;
    NSString *className = [self classNameOfRecord:record];
    if (className && [classNames containsObject:className])
        return record;
    [self noteSkippedClass:className ?: @"(unnamed)"];
    return nil;
}

- (NSString *)stringForKey:(NSString *)key inRecord:(NSDictionary *)record
{
    id value = [self objectForReference:[record objectForKey:key]];
    return [value isKindOfClass:[NSString class]] ? value : nil;
}

- (NSNumber *)numberForKey:(NSString *)key inRecord:(NSDictionary *)record
{
    id value = [record objectForKey:key];
    return [value isKindOfClass:[NSNumber class]] ? value : nil;
}

- (double)doubleForKey:(NSString *)key inRecord:(NSDictionary *)record default:(double)fallback
{
    NSNumber *value = [self numberForKey:key inRecord:record];
    return value ? [value doubleValue] : fallback;
}

- (long long)integerForKey:(NSString *)key inRecord:(NSDictionary *)record default:(long long)fallback
{
    NSNumber *value = [self numberForKey:key inRecord:record];
    return value ? [value longLongValue] : fallback;
}

- (NSData *)dataForKey:(NSString *)key inRecord:(NSDictionary *)record
{
    id value = [record objectForKey:key];
    if ([value isKindOfClass:[NSData class]])
        return value;
    value = [self objectForReference:value];
    if ([value isKindOfClass:[NSDictionary class]])
        value = [value objectForKey:@"NS.data"] ?: [value objectForKey:@"NS.bytes"];
    return [value isKindOfClass:[NSData class]] ? value : nil;
}

// Raw float vectors are stored as bytes, with exactly the number of components of the type.
- (BOOL)getFloats:(float *)floats count:(NSUInteger)count forKey:(NSString *)key inRecord:(NSDictionary *)record
{
    NSData *data = [self dataForKey:key inRecord:record];
    if ([data length] != count * sizeof(float))
        return NO;
    [data getBytes:floats length:count * sizeof(float)];
    return YES;
}

- (NSArray *)itemsForReference:(id)reference
{
    NSDictionary *record = [self objectForReference:reference];
    if (![record isKindOfClass:[NSDictionary class]])
        return nil;
    NSString *className = [self classNameOfRecord:record];
    if (![@"NSArray" isEqualToString:className] && ![@"NSMutableArray" isEqualToString:className])
        return nil;
    NSArray *items = [record objectForKey:@"NS.objects"];
    return [items isKindOfClass:[NSArray class]] ? items : nil;
}

// Decodes an object of one of the given classes once: the archive stores one record for every object however
// often it is referenced, and the decoded object is shared in the same way. Other classes are skipped.
- (id)decodeReference:(id)reference classes:(NSArray *)classNames using:(id (^)(NSDictionary *record))decoder
{
    NSNumber *index = [self indexOfReference:reference];
    if (!index)
        return nil;
    // The class is checked first so that an object referenced as one kind is never handed out as another.
    NSDictionary *record = [self recordForReference:reference classes:classNames];
    if (!record)
        return nil;
    id cached = [_decoded objectForKey:index];
    if (cached)
        return cached;
    id object = decoder(record);
    if (object)
        [_decoded setObject:object forKey:index];
    return object;
}

#pragma mark - Scene graph

- (SCNScene *)sceneFromData:(NSData *)data failure:(NSString **)failure
{
    if (![data length]) {
        *failure = @"the file is empty";
        return nil;
    }
    NSError *plistError = nil;
    NSDictionary *archive = [NSPropertyListSerialization propertyListWithData:data
                                                                      options:NSPropertyListImmutable
                                                                       format:NULL
                                                                        error:&plistError];
    if (![archive isKindOfClass:[NSDictionary class]]) {
        *failure = [NSString stringWithFormat:@"not a keyed archive (%@)",
                    plistError ? [plistError localizedDescription] : @"the top level is not a dictionary"];
        return nil;
    }
    NSArray *objects = [archive objectForKey:@"$objects"];
    NSDictionary *top = [archive objectForKey:@"$top"];
    if (![objects isKindOfClass:[NSArray class]] || ![top isKindOfClass:[NSDictionary class]]) {
        *failure = @"not a keyed archive";
        return nil;
    }
    _objects = [objects retain];

    NSDictionary *sceneRecord = [self objectForReference:[top objectForKey:@"root"]];
    if (![sceneRecord isKindOfClass:[NSDictionary class]] || ![@"SCNScene" isEqualToString:[self classNameOfRecord:sceneRecord]]) {
        *failure = @"the archive does not hold an SCNScene";
        return nil;
    }
    id rootReference = [sceneRecord objectForKey:@"rootNode"];
    NSDictionary *rootRecord = [self recordForReference:rootReference classes:[NSArray arrayWithObject:@"SCNNode"]];
    if (!rootRecord) {
        *failure = @"the scene has no root node";
        return nil;
    }

    SCNScene *scene = [[[SCNScene alloc] init] autorelease];
    [_inProgress addObject:[self indexOfReference:rootReference]];
    [self populateNode:[scene rootNode] fromRecord:rootRecord depth:1];
    [self logSkippedClasses];
    return scene;
}

- (void)logSkippedClasses
{
    if (![_skippedClasses count])
        return;
    NSMutableArray *entries = [NSMutableArray array];
    for (NSString *className in [[_skippedClasses allKeys] sortedArrayUsingSelector:@selector(compare:)])
        [entries addObject:[NSString stringWithFormat:@"%@ (%@)", className, [_skippedClasses objectForKey:className]]];
    NSLog(@"SCNScene: skipped objects of unsupported classes in the scene archive: %@", [entries componentsJoinedByString:@", "]);
}

- (void)populateNode:(SCNNode *)node fromRecord:(NSDictionary *)record depth:(NSUInteger)depth
{
    NSString *name = [self stringForKey:@"name" inRecord:record];
    if (name)
        [node setName:name];

    float v3[3], v4[4];
    if ([self getFloats:v3 count:3 forKey:@"position" inRecord:record])
        [node setPosition:(SCNVector3){ v3[0], v3[1], v3[2] }];
    if ([self getFloats:v3 count:3 forKey:@"scale" inRecord:record])
        [node setScale:(SCNVector3){ v3[0], v3[1], v3[2] }];
    // A node stores its rotation as an axis and angle, and many also as a quaternion, which wins.
    if ([self getFloats:v4 count:4 forKey:@"orientation" inRecord:record])
        [node setOrientation:(SCNVector4){ v4[0], v4[1], v4[2], v4[3] }];
    else if ([self getFloats:v4 count:4 forKey:@"rotation" inRecord:record])
        [node setRotation:(SCNVector4){ v4[0], v4[1], v4[2], v4[3] }];

    [node setHidden:[self doubleForKey:@"hidden" inRecord:record default:0] != 0];
    [node setOpacity:[self doubleForKey:@"opacity" inRecord:record default:1]];
    [node setCastsShadow:[self doubleForKey:@"castsShadow" inRecord:record default:1] != 0];
    [node setCategoryBitMask:(NSUInteger)[self integerForKey:@"categoryBitMask" inRecord:record default:1]];
    [node setRenderingOrder:(NSInteger)[self integerForKey:@"renderingOrder" inRecord:record default:0]];

    [node setLight:[self lightForReference:[record objectForKey:@"light"]]];
    [node setCamera:[self cameraForReference:[record objectForKey:@"camera"]]];
    [node setGeometry:[self geometryForReference:[record objectForKey:@"geometry"]]];

    if (depth >= SCNArchiveMaxNesting)
        return;
    for (id childReference in [self itemsForReference:[record objectForKey:@"childNodes"]]) {
        SCNNode *child = [self nodeForReference:childReference depth:depth + 1];
        // A node that was reached twice (a shared or cyclic reference) keeps its first parent.
        if (child && ![child parentNode])
            [node addChildNode:child];
    }
}

- (SCNNode *)nodeForReference:(id)reference depth:(NSUInteger)depth
{
    NSNumber *index = [self indexOfReference:reference];
    if (!index || [_inProgress containsObject:index])
        return nil;
    return [self decodeReference:reference classes:[NSArray arrayWithObject:@"SCNNode"] using:^id(NSDictionary *record) {
        SCNNode *node = [SCNNode node];
        [_inProgress addObject:index];
        [self populateNode:node fromRecord:record depth:depth];
        [_inProgress removeObject:index];
        return node;
    }];
}

@end
