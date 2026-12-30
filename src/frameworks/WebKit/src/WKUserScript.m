/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <WebKit/WKUserScript.h>
#import <WebKit/WKContentWorld.h>
#import <objc/runtime.h>

static char sourceKey, timeKey, mainFrameKey, worldKey;

@implementation WKUserScript

- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)injectionTime forMainFrameOnly:(BOOL)forMainFrameOnly {
    return [self _initWithSource:source injectionTime:injectionTime forMainFrameOnly:forMainFrameOnly inContentWorld:nil];
}

- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)injectionTime forMainFrameOnly:(BOOL)forMainFrameOnly inContentWorld:(WKContentWorld *)world {
    return [self _initWithSource:source injectionTime:injectionTime forMainFrameOnly:forMainFrameOnly inContentWorld:world];
}

- (instancetype)_initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)injectionTime forMainFrameOnly:(BOOL)forMainFrameOnly inContentWorld:(WKContentWorld *)world {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &sourceKey, source, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &timeKey, [NSNumber numberWithInteger:injectionTime], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &mainFrameKey, [NSNumber numberWithBool:forMainFrameOnly], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &worldKey, world, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (NSString *)source { return objc_getAssociatedObject(self, &sourceKey); }
- (WKUserScriptInjectionTime)injectionTime { return [objc_getAssociatedObject(self, &timeKey) integerValue]; }
- (BOOL)isForMainFrameOnly { return [objc_getAssociatedObject(self, &mainFrameKey) boolValue]; }
- (WKContentWorld *)_contentWorld { return objc_getAssociatedObject(self, &worldKey); }

- (id)copyWithZone:(NSZone *)zone {
#if __has_feature(objc_arc)
    return self;
#else
    return [self retain];
#endif
}

@end
