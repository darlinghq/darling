/*
 This file is part of Darling.

 Copyright (C) 2020 Lubos Dolezel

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

#import <MobileAsset/MAAsset.h>
#import <darling-stub-forwarding.h>
#import <dispatch/dispatch.h>

@implementation MAAsset

+ (void)startCatalogDownload:(NSString *)assetType
                     options:(MADownloadOptions *)options
         completionWithError:(void (^)(MADownloadResult result, NSError *error))completion
{
	(void)assetType;
	if (!completion) {
		return;
	}

	// Darling has no mobileassetd daemon and performs no outbound catalog downloads. Fail only after the time
	// the caller is prepared to wait: Xcode asks again as soon as it is answered.
	const int64_t maxSeconds = INT64_MAX / (int64_t)NSEC_PER_SEC;
	const int64_t timeout = [options timeoutIntervalForResource];
	const int64_t delay = timeout > 0 ? MIN(timeout, maxSeconds) * (int64_t)NSEC_PER_SEC : 0;
	void (^copied)(MADownloadResult, NSError *) = [completion copy];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay), dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		@autoreleasepool {
			NSError *error = [NSError errorWithDomain:@"MAErrorDomain"
			                                     code:MADownloadDaemonNotReady
			                                 userInfo:@{
				                                 NSLocalizedDescriptionKey: @"MobileAsset catalog download is unavailable without mobileassetd"
			                                 }];
			copied(MADownloadDaemonNotReady, error);
		}
	});
	[copied release];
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
