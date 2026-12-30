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

#import <Photos/PHPhotoLibrary.h>
#import <darling-stub-forwarding.h>

// Darling has no photo library.  An application is told that access is restricted, which is what
// macOS says where the system does not let it be granted, and every handler it passes is called.

static NSError *restrictedError(void)
{
    return [NSError errorWithDomain:PHPhotosErrorDomain code:PHPhotosErrorAccessRestricted userInfo:nil];
}

@implementation PHPhotoLibrary

+ (PHPhotoLibrary *)sharedPhotoLibrary
{
    static PHPhotoLibrary *library;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ library = [PHPhotoLibrary new]; });
    return library;
}

+ (PHAuthorizationStatus)authorizationStatusForAccessLevel:(PHAccessLevel)accessLevel
{
    return PHAuthorizationStatusRestricted;
}

+ (void)requestAuthorizationForAccessLevel:(PHAccessLevel)accessLevel handler:(void (^)(PHAuthorizationStatus))handler
{
    [self requestAuthorization:handler];
}

+ (PHAuthorizationStatus)authorizationStatus
{
    return PHAuthorizationStatusRestricted;
}

+ (void)requestAuthorization:(void (^)(PHAuthorizationStatus))handler
{
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        handler(PHAuthorizationStatusRestricted);
    });
}

- (NSError *)unavailabilityReason
{
    return restrictedError();
}

// The library never changes and never becomes available, so no observer is ever told anything.
- (void)registerAvailabilityObserver:(id<PHPhotoLibraryAvailabilityObserver>)observer {}
- (void)unregisterAvailabilityObserver:(id<PHPhotoLibraryAvailabilityObserver>)observer {}
- (void)registerChangeObserver:(id<PHPhotoLibraryChangeObserver>)observer {}
- (void)unregisterChangeObserver:(id<PHPhotoLibraryChangeObserver>)observer {}

// Nothing can be changed, so the change block is not run.
- (void)performChanges:(dispatch_block_t)changeBlock completionHandler:(void (^)(BOOL, NSError *))completionHandler
{
    if (completionHandler == nil)
        return;
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        completionHandler(NO, restrictedError());
    });
}

- (BOOL)performChangesAndWait:(dispatch_block_t)changeBlock error:(NSError **)error
{
    if (error != NULL)
        *error = restrictedError();
    return NO;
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
