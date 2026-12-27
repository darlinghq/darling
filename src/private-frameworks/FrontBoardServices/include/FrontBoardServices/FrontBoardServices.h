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
#import <Foundation/Foundation.h>

// The string values of the constants are the ones observed on macOS 26.7.3. The classes are stubs: the open
// application service and the system service have no front board to talk to, so opening an application fails.

FOUNDATION_EXPORT NSString * const FBSActivateForEventOptionTypeBackgroundContentFetching;
FOUNDATION_EXPORT NSString * const FBSDebugOptionKeyArguments;
FOUNDATION_EXPORT NSString * const FBSDebugOptionKeyEnvironment;
FOUNDATION_EXPORT NSString * const FBSDebugOptionKeyStandardErrorPath;
FOUNDATION_EXPORT NSString * const FBSDebugOptionKeyStandardOutPath;
FOUNDATION_EXPORT NSString * const FBSDebugOptionKeyWaitForDebugger;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationErrorDomain;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyActivateForEvent;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyActivateSuspended;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyDebuggingOptions;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyLSCacheGUID;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyLSSequenceNumber;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyLaunchIntent;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyLaunchOrigin;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyUnlockDevice;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyPayloadURL;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyPromptUnlockDevice;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationOptionKeyServiceAvailabilityTimeout;
FOUNDATION_EXPORT NSString * const FBSOpenApplicationServiceErrorDomain;

// The options for opening an application: a dictionary keyed by the FBSOpenApplicationOptionKey constants.
@interface FBSOpenApplicationOptions : NSObject <NSCopying> {
@private
    NSDictionary *_dictionary;
}
+ (BOOL)supportsBSXPCSecureCoding;
+ (instancetype)optionsWithDictionary:(NSDictionary *)dictionary;
@property (nonatomic, copy, readonly) NSDictionary *dictionary;
@end

@interface FBSOpenApplicationService : NSObject
+ (NSString *)serviceName;
+ (instancetype)serviceWithDefaultShellEndpoint;
+ (instancetype)currentProcessServicesDefaultShellEndpoint;
+ (instancetype)serviceWithEndpoint:(id)endpoint;
// Stub: completes with an error in FBSOpenApplicationServiceErrorDomain; no application can be opened.
- (void)openApplication:(NSString *)bundleIdentifier withOptions:(FBSOpenApplicationOptions *)options
             completion:(void (^)(id process, NSError *error))completion;
@end

@interface FBSSystemService : NSObject
+ (instancetype)sharedService;
+ (dispatch_queue_t)clientCallbackQueue;
@end
