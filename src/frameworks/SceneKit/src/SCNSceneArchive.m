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
#import <AppKit/NSColor.h>

typedef const struct __CFKeyedArchiverUID *SCNArchiveUIDRef;
extern CFTypeID _CFKeyedArchiverUIDGetTypeID(void);
extern uint32_t _CFKeyedArchiverUIDGetValue(SCNArchiveUIDRef uid);

// Recursion depth is bounded by the nesting of the archive; a hostile file must not exhaust the stack.
static const NSUInteger SCNArchiveMaxNesting = 256;

@implementation SCNSceneArchive

+ (SCNScene *)sceneFromArchiveData:(NSData *)data url:(NSURL *)url error:(NSError **)error
{
    SCNSceneArchive *archive = [[[self alloc] init] autorelease];
    BOOL reportsError = YES;
    SCNScene *scene = [archive sceneFromData:data reportsError:&reportsError];
    if (!scene && reportsError && error) {
        NSString *description = [NSString stringWithFormat:@"The document \"%@\" could not be opened.",
                                 [[url path] lastPathComponent]];
        *error = [NSError errorWithDomain:NSCocoaErrorDomain
                                     code:NSFileReadCorruptFileError
                                 userInfo:[NSDictionary dictionaryWithObjectsAndKeys:
                                     url, NSURLErrorKey, description, NSLocalizedDescriptionKey, nil]];
    }
    return scene;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _decoded = [[NSMutableDictionary alloc] init];
        _inProgress = [[NSMutableSet alloc] init];
        _skippedClasses = [[NSMutableDictionary alloc] init];
        _colors = [[NSMutableDictionary alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_objects release];
    [_decoded release];
    [_inProgress release];
    [_skippedClasses release];
    [_colors release];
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

// The references (unique-identifier values) inside a record value, which may be a container of them.
- (void)collectReferencesIn:(id)value into:(NSMutableArray *)references depth:(NSUInteger)depth
{
    if ([self indexOfReference:value]) {
        [references addObject:value];
    } else if (depth < SCNArchiveMaxNesting && [value isKindOfClass:[NSArray class]]) {
        for (id item in value)
            [self collectReferencesIn:item into:references depth:depth + 1];
    } else if (depth < SCNArchiveMaxNesting && [value isKindOfClass:[NSDictionary class]]) {
        for (id item in [value allValues])
            [self collectReferencesIn:item into:references depth:depth + 1];
    }
}

// Colors are archived by NSColor itself (a record with NSRGB, NSWhite, NSComponents and so on), so they are
// decoded by NSColor: the NSColor records are copied, with the records they need, into an archive of their own
// that NSKeyedUnarchiver reads once, the first time a color is asked for. Returns the colors by record index.
- (NSDictionary *)decodedColors
{
    if (_colorsDecoded)
        return _colors;
    _colorsDecoded = YES;

    NSMutableDictionary *roots = [NSMutableDictionary dictionary];
    for (id object in _objects) {
        if (![object isKindOfClass:[NSDictionary class]])
            continue;
        NSMutableArray *references = [NSMutableArray array];
        [self collectReferencesIn:object into:references depth:0];
        for (id reference in references) {
            NSNumber *index = [self indexOfReference:reference];
            id record = [_objects objectAtIndex:[index unsignedIntegerValue]];
            if (![roots objectForKey:index] && [record isKindOfClass:[NSDictionary class]]
                    && [@"NSColor" isEqualToString:[self classNameOfRecord:record]])
                [roots setObject:reference forKey:index];
        }
    }
    if (![roots count])
        return _colors;

    // The records the colors need (the color space of a custom color), at their own indexes.
    NSMutableArray *kept = [NSMutableArray arrayWithCapacity:[_objects count]];
    for (NSUInteger i = 0; i < [_objects count]; i++)
        [kept addObject:@"$null"];
    NSMutableArray *pending = [NSMutableArray arrayWithArray:[roots allValues]];
    NSMutableSet *visited = [NSMutableSet set];
    while ([pending count]) {
        id reference = [pending lastObject];
        NSNumber *index = [self indexOfReference:reference];
        [pending removeLastObject];
        if ([visited containsObject:index])
            continue;
        [visited addObject:index];
        id record = [_objects objectAtIndex:[index unsignedIntegerValue]];
        [kept replaceObjectAtIndex:[index unsignedIntegerValue] withObject:record];
        [self collectReferencesIn:record into:pending depth:0];
    }

    NSMutableDictionary *top = [NSMutableDictionary dictionary];
    for (NSNumber *index in roots)
        [top setObject:[roots objectForKey:index] forKey:[index stringValue]];
    NSDictionary *colorArchive = [NSDictionary dictionaryWithObjectsAndKeys:
        @"NSKeyedArchiver", @"$archiver", [NSNumber numberWithInt:100000], @"$version", top, @"$top", kept, @"$objects", nil];
    NSData *colorData = [NSPropertyListSerialization dataWithPropertyList:colorArchive
                                                                   format:NSPropertyListBinaryFormat_v1_0
                                                                  options:0
                                                                    error:NULL];
    if (!colorData)
        return _colors;
    @try {
        NSKeyedUnarchiver *unarchiver = [[[NSKeyedUnarchiver alloc] initForReadingWithData:colorData] autorelease];
        [unarchiver setRequiresSecureCoding:YES];
        for (NSNumber *index in roots) {
            NSColor *color = [unarchiver decodeObjectOfClass:[NSColor class] forKey:[index stringValue]];
            if (color)
                [_colors setObject:color forKey:index];
        }
        [unarchiver finishDecoding];
    } @catch (NSException *exception) {
        // A color that cannot be decoded stays nil.
    }
    return _colors;
}

- (NSColor *)colorForReference:(id)reference
{
    NSNumber *index = [self indexOfReference:reference];
    return index ? [[self decodedColors] objectForKey:index] : nil;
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
    if ([items isKindOfClass:[NSArray class]])
        return items;
    // The older layout (written by macOS 10.14, still read everywhere) has one key per member.
    NSMutableArray *members = [NSMutableArray array];
    for (NSUInteger i = 0; i < [record count]; i++) {
        id member = [record objectForKey:[NSString stringWithFormat:@"NS.object.%lu", (unsigned long)i]];
        if (!member)
            break;
        [members addObject:member];
    }
    return [members count] ? members : nil;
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

- (SCNScene *)sceneFromData:(NSData *)data reportsError:(BOOL *)reportsError
{
    if (![data length])
        return nil;
    NSPropertyListFormat format = 0;
    NSDictionary *archive = [NSPropertyListSerialization propertyListWithData:data
                                                                      options:NSPropertyListImmutable
                                                                       format:&format
                                                                        error:NULL];
    // QUIRK: contents that start as a binary property list ("bplist00") but cannot be parsed as one make the
    // load fail without an error, while any other unparsable content (text, XML) fails with
    // NSFileReadCorruptFileError. Not documented. Evidence: black-box observation of
    // +[SCNScene sceneWithURL:options:error:] on macOS 10.14.4 and 26.7.3 (tier 2) with truncated and garbled
    // .scn files. Test: scenekit_scene_archive (TestFailureErrors).
    if ([data length] >= 8 && memcmp([data bytes], "bplist00", 8) == 0 && (!archive || format != NSPropertyListBinaryFormat_v1_0)) {
        *reportsError = NO;
        return nil;
    }
    if (![archive isKindOfClass:[NSDictionary class]])
        return nil;
    NSArray *objects = [archive objectForKey:@"$objects"];
    NSDictionary *top = [archive objectForKey:@"$top"];
    if (![objects isKindOfClass:[NSArray class]] || ![top isKindOfClass:[NSDictionary class]])
        return nil;
    _objects = [objects retain];

    NSDictionary *sceneRecord = [self objectForReference:[top objectForKey:@"root"]];
    if (![sceneRecord isKindOfClass:[NSDictionary class]] || ![@"SCNScene" isEqualToString:[self classNameOfRecord:sceneRecord]])
        return nil;
    id rootReference = [sceneRecord objectForKey:@"rootNode"];
    NSDictionary *rootRecord = [self recordForReference:rootReference classes:[NSArray arrayWithObject:@"SCNNode"]];
    if (!rootRecord)
        return nil;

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
