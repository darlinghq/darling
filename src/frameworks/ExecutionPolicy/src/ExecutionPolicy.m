/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <ExecutionPolicy/ExecutionPolicy.h>
#import <dispatch/dispatch.h>

NSErrorDomain const EPErrorDomain = @"EPErrorDomain";

__attribute__((visibility("hidden")))
static void EPSetError(NSError **error, EPError code, NSString *description)
{
    if (error != NULL) {
        NSDictionary *userInfo = (description != nil) ? @{NSLocalizedDescriptionKey: description} : nil;
        *error = [NSError errorWithDomain:EPErrorDomain code:code userInfo:userInfo];
    }
}

@implementation EPExecutionPolicy

- (instancetype)init
{
    return [super init];
}

- (BOOL)addPolicyExceptionForURL:(NSURL *)url error:(NSError **)error
{
    if (url == nil || ![url isKindOfClass:[NSURL class]] || ![url isFileURL]) {
        EPSetError(error, EPErrorGeneric, @"URL must be a local file URL");
        return NO;
    }

    NSString *path = [url path];
    if (path == nil || [path length] == 0 || ![[NSFileManager defaultManager] fileExistsAtPath:path]) {
        EPSetError(error, EPErrorGeneric, @"File does not exist at URL");
        return NO;
    }

    return YES;
}

@end

@implementation EPDeveloperTool

- (instancetype)init
{
    return [super init];
}

- (EPDeveloperToolStatus)authorizationStatus
{
    return EPDeveloperToolStatusAuthorized;
}

- (void)requestDeveloperToolAccessWithCompletionHandler:(void (^)(BOOL granted))handler
{
    if (handler == nil) {
        return;
    }

    void (^copiedHandler)(BOOL granted) = [handler copy];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        copiedHandler(YES);
    });
    [copiedHandler release];
}

@end
