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

#if __has_feature(objc_arc)
#import "WKURLSchemeLoad.h"

@implementation WKURLSchemeTaskImpl {
    __weak id<WKURLSchemeLoadClient> _client;
    BOOL _finished;
    BOOL _receivedResponse;
}

@synthesize request = _request;

- (instancetype)initWithRequest:(NSURLRequest *)request client:(id<WKURLSchemeLoadClient>)client {
    if ((self = [super init])) {
        _request = [request copy];
        _client = client;
    }
    return self;
}

- (void)_requireActive {
    if (_finished) {
        [NSException raise:NSInternalInconsistencyException format:@"The URL scheme task has already ended."];
    }
}

- (void)didReceiveResponse:(NSURLResponse *)response {
    [self _requireActive];
    _receivedResponse = YES;
    [_client didReceiveResponse:response];
}

- (void)didReceiveData:(NSData *)data {
    [self _requireActive];
    if (!_receivedResponse) {
        [NSException raise:NSInternalInconsistencyException format:@"The URL scheme task requires a response before data."];
    }
    [_client didReceiveData:data];
}

- (void)didFinish {
    [self _requireActive];
    if (!_receivedResponse) {
        [NSException raise:NSInternalInconsistencyException format:@"The URL scheme task requires a response before finishing."];
    }
    _finished = YES;
    [_client didFinish];
}

- (void)didFailWithError:(NSError *)error {
    [self _requireActive];
    _finished = YES;
    [_client didFailWithError:error];
}

- (void)cancel {
    _finished = YES;
}

@end
#else
#import <WebKit/WKURLSchemeTaskImpl.h>
#import <darling-stub-forwarding.h>

@implementation WKURLSchemeTaskImpl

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

#endif
