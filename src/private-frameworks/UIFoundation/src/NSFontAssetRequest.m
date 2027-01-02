/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <UIFoundation/NSFontAssetRequest.h>
#import <AppKit/NSFontDescriptor.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#if __BLOCKS__
#import <dispatch/dispatch.h>
#endif

static const char fontAssetRequestStateKey;

@interface UIFAssetRequestState : NSObject {
@public
    NSProgress *progress;
    // Those of the descriptors whose fonts are there, which are told of when the request has finished.
    NSArray *available;
    BOOL requiresDownload;
    BOOL finished;
}
@end

@implementation UIFAssetRequestState
- (void) dealloc {
    [progress release];
    [available release];
    [super dealloc];
}
@end

@implementation NSFontAssetRequest

- (instancetype) initWithFontDescriptors: (NSArray *) descriptors options: (NSFontAssetRequestOptions) options {
    if ((self = [super init]) != nil) {
        NSMutableArray *available = [NSMutableArray array];
        for (NSFontDescriptor *descriptor in descriptors)
            if (![descriptor requiresFontAssetRequest])
                [available addObject: descriptor];
        UIFAssetRequestState *state = [[UIFAssetRequestState alloc] init];
        state->available = [available copy];
        state->requiresDownload = [available count] != [descriptors count];
        state->progress = [[NSProgress discreteProgressWithTotalUnitCount: [descriptors count]] retain];
        objc_setAssociatedObject(self, &fontAssetRequestStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [state release];
    }
    return self;
}

- (instancetype) init {
    return [self initWithFontDescriptors: nil options: 0];
}

- (NSProgress *) progress {
    UIFAssetRequestState *state = objc_getAssociatedObject(self, &fontAssetRequestStateKey);
    return state != nil ? state->progress : nil;
}

- (NSArray *) downloadedFontDescriptors {
    UIFAssetRequestState *state = objc_getAssociatedObject(self, &fontAssetRequestStateKey);
    return state->finished ? state->available : [NSArray array];
}

#if __BLOCKS__
// Fonts that are there need no download; there is nothing to download others from. The handler is not called on the main
// thread (macOS 10.14.4 and 27.3); what it returns is whether to go on with a request, and this one is over.
- (void) downloadFontAssetsWithCompletionHandler: (BOOL (^)(NSError *)) completionHandler {
    UIFAssetRequestState *state = objc_getAssociatedObject(self, &fontAssetRequestStateKey);
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        state->finished = YES;
        if (completionHandler != nil)
            completionHandler(state->requiresDownload
                    ? [NSError errorWithDomain: NSCocoaErrorDomain code: NSFeatureUnsupportedError userInfo: nil] : nil);
        [pool release];
    });
}
#endif

@end
