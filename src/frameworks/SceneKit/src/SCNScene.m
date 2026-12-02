/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <SceneKit/SCNScene.h>
#import <SceneKit/SCNNode.h>
#import <SceneKit/SCNSceneSource.h>
#import <SceneKit/SceneKit.h>
#import "SCNSceneArchive.h"
#import <darling-stub-forwarding.h>

@implementation SCNScene

- (instancetype)init
{
    if ((self = [super init]))
        _rootNode = [[SCNNode alloc] init];
    return self;
}

- (void)dealloc
{
    [_rootNode release];
    [super dealloc];
}

- (SCNNode *)rootNode
{
    return _rootNode;
}

+ (instancetype)sceneNamed:(NSString *)name
{
    return [self sceneNamed:name inDirectory:nil options:nil];
}

+ (instancetype)sceneNamed:(NSString *)name inDirectory:(NSString *)directory options:(NSDictionary *)options
{
    if (![name isKindOfClass:[NSString class]] || [name length] == 0)
        return nil;

    NSString *base = [[NSBundle mainBundle] resourcePath];
    if ([directory length])
        base = [base stringByAppendingPathComponent:directory];
    NSString *path = [base stringByAppendingPathComponent:name];
    BOOL isDirectory = NO;
    if (![[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDirectory] || isDirectory) {
        // A name without an extension refers to the .scn file of that name.
        path = [path stringByAppendingPathExtension:@"scn"];
        if (![[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDirectory] || isDirectory)
            return nil;
    }

    NSError *error = nil;
    SCNScene *scene = [self sceneWithURL:[NSURL fileURLWithPath:path] options:options error:&error];
    if (!scene)
        NSLog(@"SCNScene: cannot load the scene named %@: %@", name, [error localizedDescription]);
    return scene;
}

+ (instancetype)sceneWithURL:(NSURL *)url options:(NSDictionary *)options error:(NSError **)error
{
    if (![url isKindOfClass:[NSURL class]] || ![url isFileURL]) {
        if (error) {
            *error = [NSError errorWithDomain:SCNErrorDomain
                                         code:SCNSceneSourceStatusError
                                     userInfo:[NSDictionary dictionaryWithObject:@"only file URLs can be loaded"
                                                                          forKey:NSLocalizedDescriptionKey]];
        }
        return nil;
    }
    NSError *readError = nil;
    NSData *data = [NSData dataWithContentsOfURL:url options:0 error:&readError];
    if (!data) {
        if (error) {
            *error = [NSError errorWithDomain:SCNErrorDomain
                                         code:SCNSceneSourceStatusError
                                     userInfo:[NSDictionary dictionaryWithObjectsAndKeys:
                                         @"the scene file cannot be read", NSLocalizedDescriptionKey,
                                         readError, NSUnderlyingErrorKey, nil]];
        }
        return nil;
    }
    return [SCNSceneArchive sceneFromArchiveData:data error:error];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
