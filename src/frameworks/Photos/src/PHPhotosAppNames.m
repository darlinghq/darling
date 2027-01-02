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
#import <Foundation/Foundation.h>
#import <Photos/PHAssetCollection.h>
#import <Photos/PHAssetCollectionReference.h>
#import <Photos/PHChangeRequest.h>
#import <Photos/PHObject.h>
#import <Photos/PHObjectReference.h>
#import <darling-stub-forwarding.h>

// Private names that the Photos app links. Darling has no photo library, sharing or search service behind the classes, so
// unknown messages are logged and answered with nil. Superclasses, protocols and values as on macOS 26.7.3.
// One gap: PHObject here has no NSCopying yet, so the classes below it have none either.
// Test: tests/src/photos_app_names.m

const NSUInteger PHAssetExportRequestMaximumAnalyticsIntervalEvents = 10;

BOOL PHPhotosHighlightTypeConsideredTrip(NSUInteger type)
{
    return type == 1 || type == 2 || type == 4;
}

// YES on macOS. There is no analysis service here.
BOOL PHSensitiveContentAnalysisAvailable(void)
{
    return NO;
}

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

@interface PHAssetDeleteOptions : NSObject <NSCopying>
@end
PLACEHOLDER(PHAssetDeleteOptions)
EMPTY_COPYING
@end

@interface PHCollectionShareAssetSource : NSObject
@end
PLACEHOLDER(PHCollectionShareAssetSource)
@end

@interface PHDuplicateDetection : NSObject
@end
PLACEHOLDER(PHDuplicateDetection)
@end

@interface PHPhotoLibraryManager : NSObject
@end
PLACEHOLDER(PHPhotoLibraryManager)
@end

@interface PHPublicEventInfo : NSObject <NSCopying, NSSecureCoding>
@end
PLACEHOLDER(PHPublicEventInfo)
EMPTY_COPYING
EMPTY_CODING
@end

@interface PHResourceLocalAvailabilityRequest : NSObject
@end
PLACEHOLDER(PHResourceLocalAvailabilityRequest)
@end

@interface PHResourceLocalAvailabilityRequestOptions : NSObject
@end
PLACEHOLDER(PHResourceLocalAvailabilityRequestOptions)
@end

@interface PHSearchQueryAnnotation : NSObject <NSSecureCoding>
@end
PLACEHOLDER(PHSearchQueryAnnotation)
EMPTY_CODING
@end

@interface PHSearchQueryManager : NSObject
@end
PLACEHOLDER(PHSearchQueryManager)
@end

@interface PHSearchQueryOptions : NSObject <NSCopying>
@end
PLACEHOLDER(PHSearchQueryOptions)
EMPTY_COPYING
@end

@interface PHSearchResult : NSObject <NSSecureCoding>
@end
PLACEHOLDER(PHSearchResult)
EMPTY_CODING
@end

@interface PHSearchUtility : NSObject
@end
PLACEHOLDER(PHSearchUtility)
@end

@interface PHSensitiveContentAnalysisUtility : NSObject
@end
PLACEHOLDER(PHSensitiveContentAnalysisUtility)
@end

@interface PHTransientAssetCollectionOptions : NSObject
@end
PLACEHOLDER(PHTransientAssetCollectionOptions)
@end

@interface PHUserFeedback : NSObject <NSCopying, NSSecureCoding>
@end
PLACEHOLDER(PHUserFeedback)
EMPTY_COPYING
EMPTY_CODING
@end

// These inherit the forwarding of the Photos classes above them.

@interface PHCollectionShare : PHAssetCollection
@end
@implementation PHCollectionShare
@end

@interface PHCollectionShareChangeRequest : PHChangeRequest
@end
@implementation PHCollectionShareChangeRequest
@end

@interface PHShareParticipant : PHObject
@end
@implementation PHShareParticipant
@end

@interface PHSocialGroup : PHObject
@end
@implementation PHSocialGroup
@end

@interface PHSocialGroupReference : PHObjectReference
@end
@implementation PHSocialGroupReference
@end

@interface PHUtilityCollection : PHAssetCollection
@end
@implementation PHUtilityCollection
@end

@interface PHUtilityCollectionReference : PHAssetCollectionReference
@end
@implementation PHUtilityCollectionReference
@end
