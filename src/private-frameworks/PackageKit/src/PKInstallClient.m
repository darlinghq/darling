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

#import <PackageKit/PackageKit.h>
#import <darling-stub-forwarding.h>
#include <unistd.h>
#include <InstallerEngine.h>

@implementation PKInstallClient

@synthesize request = _request;
@synthesize delegate = _delegate;

- (instancetype)initWithRequest:(PKInstallRequest *)request delegate:(id)delegate options:(NSUInteger)options error:(NSError **)error
{
    if ((self = [super init])) {
        _request = request;
        _delegate = delegate;
        _options = options;
        [self start];
    }
    return self;
}

// Reports progress to the delegate with the arguments in the types its method declares.
static void ReportProgress(PKInstallClient *client, id delegate, NSInteger state, id package, double progress, double timeRemaining)
{
    SEL selector = @selector(installClient:currentState:package:progress:timeRemaining:);
    NSMethodSignature *signature = [delegate methodSignatureForSelector:selector];

    if (![delegate respondsToSelector:selector] || signature == nil || [signature numberOfArguments] != 7) {
        return;
    }

    NSInvocation *invocation = [NSInvocation invocationWithMethodSignature:signature];

    [invocation setSelector:selector];
    [invocation setArgument:&client atIndex:2];
    for (NSUInteger index = 3; index < 7; index++) {
        const char *type = [signature getArgumentTypeAtIndex:index];
        double real = index == 5 ? progress : timeRemaining;

        switch (type[0]) {
            case '@': {
                __unsafe_unretained id object = (index == 5) ? package : nil;

                [invocation setArgument:&object atIndex:index];
                break;
            }
            case 'f': {
                float single = (float)real;

                [invocation setArgument:&single atIndex:index];
                break;
            }
            case 'd':
                [invocation setArgument:&real atIndex:index];
                break;
            default: {
                NSInteger integer = state;

                [invocation setArgument:&integer atIndex:index];
                break;
            }
        }
    }
    [invocation invokeWithTarget:delegate];
}

// Runs the installer engine for the packages of the request, one after another, on a background queue, and reports
// to the delegate: it begins, progresses after each package, then finishes or fails with the engine's message.
- (void)start
{
    id<PKInstallClientDelegate> delegate = _delegate;
    NSArray *specifiers = [_request.packages copy];
    NSString *destination = _request.destinationPath;

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        if ([delegate respondsToSelector:@selector(installClientDidBegin:)]) {
            [delegate installClientDidBegin:self];
        }
        ReportProgress(self, delegate, 0, nil, 0, 0);
        for (NSUInteger index = 0; index < [specifiers count]; index++) {
            PKPackageSpecifier *specifier = specifiers[index];
            char message[1024];
            int status = DarlingInstallerInstall([specifier.packagePath fileSystemRepresentation], [destination fileSystemRepresentation],
                                                 NULL, NULL, message, sizeof message);

            if (status != 0) {
                NSError *error = [NSError errorWithDomain:PKInstallErrorDomain code:1
                                                 userInfo:@{NSLocalizedDescriptionKey: [NSString stringWithUTF8String:message]}];

                if ([delegate respondsToSelector:@selector(installClient:didFailWithError:)]) {
                    [delegate installClient:self didFailWithError:error];
                }
                return;
            }
            ReportProgress(self, delegate, 1, specifier.package, (double)(index + 1) / [specifiers count], 0);
        }
        if ([delegate respondsToSelector:@selector(installClientDidFinish:)]) {
            [delegate installClientDidFinish:self];
        }
    });
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
