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

// The configuration objects of WKWebView that the stub framework offers, for builds without the webkit
// component: they keep what a program sets.

#import <Foundation/Foundation.h>
#import <objc/runtime.h>

typedef NSInteger WKContentMode;

@interface WKContentWorld : NSObject {
    NSString *_name;
}
@end

@implementation WKContentWorld

static WKContentWorld *namedWorld(Class cls, NSString *key, NSString *name)
{
    static NSMutableDictionary *worlds;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ worlds = [NSMutableDictionary new]; });
    @synchronized (worlds) {
        WKContentWorld *world = [worlds objectForKey:key];
        if (world == nil) {
            world = [[[cls alloc] init] autorelease];
            world->_name = [name copy];
            [worlds setObject:world forKey:key];
        }
        return world;
    }
}

+ (WKContentWorld *)pageWorld
{
    return namedWorld(self, @"page", nil);
}

+ (WKContentWorld *)defaultClientWorld
{
    return namedWorld(self, @"client", nil);
}

+ (WKContentWorld *)worldWithName:(NSString *)name
{
    return namedWorld(self, [@"name:" stringByAppendingString:name], name);
}

- (NSString *)name
{
    return _name;
}

- (void)dealloc
{
    [_name release];
    [super dealloc];
}

@end

@interface WKWebpagePreferences : NSObject <NSCopying> {
    WKContentMode _preferredContentMode;
    BOOL _allowsContentJavaScript;
}
@end

@implementation WKWebpagePreferences

- (instancetype)init
{
    if ((self = [super init])) {
        _allowsContentJavaScript = YES;
    }
    return self;
}

- (WKContentMode)preferredContentMode
{
    return _preferredContentMode;
}

- (void)setPreferredContentMode:(WKContentMode)mode
{
    _preferredContentMode = mode;
}

- (BOOL)allowsContentJavaScript
{
    return _allowsContentJavaScript;
}

- (void)setAllowsContentJavaScript:(BOOL)allows
{
    _allowsContentJavaScript = allows;
}

- (id)copyWithZone:(NSZone *)zone
{
    WKWebpagePreferences *copy = [[[self class] allocWithZone:zone] init];
    copy->_preferredContentMode = _preferredContentMode;
    copy->_allowsContentJavaScript = _allowsContentJavaScript;
    return copy;
}

@end
