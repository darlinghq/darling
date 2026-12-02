// Copyright (C) 2026 Darling Developers
//
// Reads the scene archives that SceneKit writes to .scn files (keyed archives, NSKeyedArchiver layout)
// into SCNScene objects. Internal to the SceneKit framework.

#import <Foundation/Foundation.h>

@class SCNScene;

@interface SCNSceneArchive : NSObject
{
    NSArray *_objects;
    NSMutableDictionary *_decoded;
    NSMutableSet *_inProgress;
    NSMutableDictionary *_skippedClasses;
}

// Returns nil and sets *error (domain SCNErrorDomain, code SCNSceneSourceStatusError) if the data is not a
// scene archive. Objects of classes this implementation does not know are left out of the scene and
// reported once, in a single log line per load.
+ (SCNScene *)sceneFromArchiveData:(NSData *)data error:(NSError **)error;

@end

// The access to the archive's records, for the decoders of the individual classes.
@interface SCNSceneArchive (Records)
- (NSDictionary *)recordForReference:(id)reference classes:(NSArray *)classNames;
- (NSString *)stringForKey:(NSString *)key inRecord:(NSDictionary *)record;
- (NSNumber *)numberForKey:(NSString *)key inRecord:(NSDictionary *)record;
- (double)doubleForKey:(NSString *)key inRecord:(NSDictionary *)record default:(double)fallback;
- (long long)integerForKey:(NSString *)key inRecord:(NSDictionary *)record default:(long long)fallback;
- (NSData *)dataForKey:(NSString *)key inRecord:(NSDictionary *)record;
- (BOOL)getFloats:(float *)floats count:(NSUInteger)count forKey:(NSString *)key inRecord:(NSDictionary *)record;
- (NSArray *)itemsForReference:(id)reference;
- (id)decodeReference:(id)reference classes:(NSArray *)classNames using:(id (^)(NSDictionary *record))decoder;
@end

@class SCNLight, SCNCamera, SCNGeometry;

// The decoders of the classes below a node.
@interface SCNSceneArchive (Objects)
- (SCNLight *)lightForReference:(id)reference;
- (SCNCamera *)cameraForReference:(id)reference;
- (SCNGeometry *)geometryForReference:(id)reference;
@end
