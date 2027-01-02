/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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
#import <UIKit/UIKit.h>
#import <darling-stub-forwarding.h>

// Private classes that Podcasts and Books link. Darling has no media library, cloud or route service behind them, so
// unknown messages are logged and answered with nil. Superclasses and protocols as on macOS 26.7.3.
// Test: tests/src/mediaplayer_podcasts_classes.m

#define PLACEHOLDER(name) \
@implementation name \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }

// Nothing is kept: an archive written elsewhere loses its contents here, so reading one is logged.
#define EMPTY_CODING \
+ (BOOL)supportsSecureCoding { return YES; } \
- (instancetype)initWithCoder:(NSCoder *)coder { NSLog(@"Stub called: contents of an archived %@ are ignored", [self class]); return [self init]; } \
- (void)encodeWithCoder:(NSCoder *)coder { }

#define EMPTY_COPYING \
- (id)copyWithZone:(NSZone *)zone { return [[[self class] allocWithZone: zone] init]; }

// A set that cannot change is its own copy, and so equals it as a dictionary key.
#define SET_COPYING \
- (id)copyWithZone:(NSZone *)zone { return self; }

@interface MPArtworkCatalog : NSObject
@end
PLACEHOLDER(MPArtworkCatalog)
@end

@interface MPAVRoutingController : NSObject
@end
PLACEHOLDER(MPAVRoutingController)
@end

@interface MPAVRoutingDataSource : NSObject
@end
PLACEHOLDER(MPAVRoutingDataSource)
@end

@interface MPCloudController : NSObject
@end
PLACEHOLDER(MPCloudController)
@end

@interface MPRequestResponseController : NSObject
@end
PLACEHOLDER(MPRequestResponseController)
@end

@interface MPTranscriptAlignment : NSObject
@end
PLACEHOLDER(MPTranscriptAlignment)
@end

@interface MPVolumeController : NSObject
@end
PLACEHOLDER(MPVolumeController)
@end

@interface MPVolumeHardwareButtonController : NSObject
@end
PLACEHOLDER(MPVolumeHardwareButtonController)
@end

@interface MPAVEndpointRoutingDataSource : MPAVRoutingDataSource
@end
PLACEHOLDER(MPAVEndpointRoutingDataSource)
@end

@interface MPAVRoute : NSObject <NSSecureCoding>
@end
PLACEHOLDER(MPAVRoute)
EMPTY_CODING
@end

@interface MPAVEndpointRoute : MPAVRoute
@end
PLACEHOLDER(MPAVEndpointRoute)
@end

@interface MPRemotePlaybackQueue : NSObject <NSSecureCoding>
@end
PLACEHOLDER(MPRemotePlaybackQueue)
EMPTY_CODING
@end

@interface MPEmptyPlaybackQueue : MPRemotePlaybackQueue
@end
PLACEHOLDER(MPEmptyPlaybackQueue)
@end

@interface MPGenericTracklistPlaybackQueue : MPRemotePlaybackQueue
@end
PLACEHOLDER(MPGenericTracklistPlaybackQueue)
@end

@interface MPLocalMediaQueryRemotePlaybackQueue : MPRemotePlaybackQueue
@end
PLACEHOLDER(MPLocalMediaQueryRemotePlaybackQueue)
@end

@interface MPIdentifierSet : NSObject <NSCopying, NSSecureCoding>
@end
PLACEHOLDER(MPIdentifierSet)
EMPTY_CODING
SET_COPYING
@end

@interface MPPropertySet : NSObject <NSCopying, NSMutableCopying, NSSecureCoding>
@end
PLACEHOLDER(MPPropertySet)
EMPTY_CODING
SET_COPYING
- (id)mutableCopyWithZone:(NSZone *)zone { return [[[self class] allocWithZone: zone] init]; }
@end

@interface MPModelObject : NSObject <NSCopying, NSSecureCoding>
@end
PLACEHOLDER(MPModelObject)
EMPTY_CODING
EMPTY_COPYING
@end

@interface MPModelPodcastChapter : MPModelObject
@end
PLACEHOLDER(MPModelPodcastChapter)
@end

@interface MPModelPodcastEpisode : MPModelObject
@end
PLACEHOLDER(MPModelPodcastEpisode)
@end

@interface MPContentItem : NSObject
@end
PLACEHOLDER(MPContentItem)
@end

@interface MPNowPlayingContentItem : MPContentItem <NSCopying>
@end
PLACEHOLDER(MPNowPlayingContentItem)
EMPTY_COPYING
@end

@interface MPRemoteCommandStatus : NSObject <NSCopying>
@end
PLACEHOLDER(MPRemoteCommandStatus)
EMPTY_COPYING
@end

// macOS has a private UIWindow subclass in between.
@interface MPModalPresentationWindow : UIWindow
@end
PLACEHOLDER(MPModalPresentationWindow)
@end
