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
#import <FrontBoardServices/FrontBoardServices.h>

NSString * const FBSActivateForEventOptionTypeBackgroundContentFetching = @"__BGContentFetching";
NSString * const FBSDebugOptionKeyArguments = @"__Arguments";
NSString * const FBSDebugOptionKeyEnvironment = @"__Environment";
NSString * const FBSDebugOptionKeyStandardErrorPath = @"__StandardErrorPath";
NSString * const FBSDebugOptionKeyStandardOutPath = @"__StandardOutPath";
NSString * const FBSDebugOptionKeyWaitForDebugger = @"__WaitForDebugger";
NSString * const FBSOpenApplicationErrorDomain = @"FBSOpenApplicationErrorDomain";
NSString * const FBSOpenApplicationOptionKeyActivateForEvent = @"__ActivateForEvent";
NSString * const FBSOpenApplicationOptionKeyActivateSuspended = @"__ActivateSuspended";
NSString * const FBSOpenApplicationOptionKeyDebuggingOptions = @"__DebugOptions";
NSString * const FBSOpenApplicationOptionKeyLSCacheGUID = @"__LSCacheGUID";
NSString * const FBSOpenApplicationOptionKeyLSSequenceNumber = @"__LSSequenceNumber";
NSString * const FBSOpenApplicationOptionKeyLaunchIntent = @"__LaunchIntent";
NSString * const FBSOpenApplicationOptionKeyLaunchOrigin = @"__LaunchOrigin";
NSString * const FBSOpenApplicationOptionKeyUnlockDevice = @"__UnlockDevice";
NSString * const FBSOpenApplicationOptionKeyPayloadURL = @"__PayloadURL";
NSString * const FBSOpenApplicationOptionKeyPromptUnlockDevice = @"__PromptUnlockDevice";
NSString * const FBSOpenApplicationOptionKeyServiceAvailabilityTimeout = @"__ServiceAvailabilityTimeout";
NSString * const FBSOpenApplicationServiceErrorDomain = @"FBSOpenApplicationServiceErrorDomain";

@implementation FBSOpenApplicationOptions

+ (BOOL)supportsBSXPCSecureCoding
{
    return YES;
}

+ (instancetype)optionsWithDictionary:(NSDictionary *)dictionary
{
    FBSOpenApplicationOptions *options = [[self alloc] init];
    options->_dictionary = [dictionary copy] ?: @{};
    return [options autorelease];
}

- (NSDictionary *)dictionary
{
    return _dictionary ?: @{};
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[FBSOpenApplicationOptions optionsWithDictionary:_dictionary] retain];
}

- (void)dealloc
{
    [_dictionary release];
    [super dealloc];
}
@end

// Stub: the name of the service is not established (the original's is not documented).
@implementation FBSOpenApplicationService
+ (NSString *)serviceName
{
    return @"com.apple.frontboard.open-application";
}

+ (instancetype)serviceWithDefaultShellEndpoint
{
    return [[[self alloc] init] autorelease];
}

+ (instancetype)currentProcessServicesDefaultShellEndpoint
{
    return [[[self alloc] init] autorelease];
}

+ (instancetype)serviceWithEndpoint:(id)endpoint
{
    return [[[self alloc] init] autorelease];
}

- (void)openApplication:(NSString *)bundleIdentifier withOptions:(FBSOpenApplicationOptions *)options
             completion:(void (^)(id process, NSError *error))completion
{
    if (completion) {
        NSError *error = [NSError errorWithDomain:FBSOpenApplicationServiceErrorDomain code:1
            userInfo:@{NSLocalizedDescriptionKey: @"No front board is available to open applications"}];
        completion(nil, error);
    }
}
@end

@implementation FBSSystemService
+ (instancetype)sharedService
{
    static FBSSystemService *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ shared = [[self alloc] init]; });
    return shared;
}

+ (dispatch_queue_t)clientCallbackQueue
{
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ queue = dispatch_queue_create("org.darlinghq.frontboardservices.client", DISPATCH_QUEUE_SERIAL); });
    return queue;
}
@end
