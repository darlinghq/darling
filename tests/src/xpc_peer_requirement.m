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
/* Peer code signing requirements: xpc_connection_set_peer_code_signing_requirement and
 * the NSXPCConnection and NSXPCListener counterparts, as observed on macOS 26.7.3.
 * The program talks to itself through anonymous listeners, so the peer is always the
 * program, built as "xpc_peer_requirement" so that this is its signing identifier. */
#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static NSString * const Mine = @"identifier \"xpc_peer_requirement\"";
static NSString * const Other = @"identifier \"org.darlinghq.someone-else\"";

@protocol Echo
- (void)echo:(NSString *)text reply:(void (^)(NSString *))reply;
@end

@interface Service : NSObject <NSXPCListenerDelegate, Echo>
@property (atomic) int accepted;
@end

@implementation Service
- (void)echo:(NSString *)text reply:(void (^)(NSString *))reply
{
	reply(text);
}

- (BOOL)listener:(NSXPCListener *)listener shouldAcceptNewConnection:(NSXPCConnection *)connection
{
	self.accepted++;
	connection.exportedInterface = [NSXPCInterface interfaceWithProtocol:@protocol(Echo)];
	connection.exportedObject = self;
	[connection resume];
	return YES;
}
@end

/* The error code of one message, or 0 when it was answered. */
static NSInteger call(NSString *listenerRequirement, NSString *connectionRequirement, int *accepted)
{
	Service *service = [Service new];
	NSXPCListener *listener = [NSXPCListener anonymousListener];
	if (listenerRequirement != nil)
		[listener setConnectionCodeSigningRequirement:listenerRequirement];
	listener.delegate = service;
	[listener resume];
	NSXPCConnection *connection = [[NSXPCConnection alloc] initWithListenerEndpoint:listener.endpoint];
	if (connectionRequirement != nil)
		[connection setCodeSigningRequirement:connectionRequirement];
	connection.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(Echo)];
	[connection resume];
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block NSInteger code = -1;
	[[connection remoteObjectProxyWithErrorHandler:^(NSError *error) {
		code = error.code;
		dispatch_semaphore_signal(done);
	}] echo:@"hello" reply:^(NSString *text) {
		code = [text isEqualToString:@"hello"] ? 0 : -2;
		dispatch_semaphore_signal(done);
	}];
	CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC)) == 0);
	*accepted = service.accepted;
	[connection invalidate];
	[listener invalidate];
	return code;
}

static BOOL raises(void (^block)(void))
{
	@try {
		block();
	} @catch (NSException *exception) {
		return [exception.name isEqualToString:NSInvalidArgumentException];
	}
	return NO;
}

int main(void)
{
	@autoreleasepool {
		xpc_connection_t plain = xpc_connection_create(NULL, NULL);
		xpc_connection_set_event_handler(plain, ^(xpc_object_t event) {});
		CHECK(xpc_connection_set_peer_code_signing_requirement(plain, "((") != 0);
		CHECK(xpc_connection_set_peer_code_signing_requirement(plain, [Mine UTF8String]) == 0);
		xpc_connection_resume(plain);
		xpc_connection_cancel(plain);

		CHECK(raises(^{ [[NSXPCListener anonymousListener] setConnectionCodeSigningRequirement:@"(("]; }));
		CHECK(raises(^{ [[[NSXPCConnection alloc] initWithMachServiceName:@"org.darlinghq.none" options:0] setCodeSigningRequirement:@"(("]; }));

		int accepted;
		CHECK(call(nil, nil, &accepted) == 0 && accepted == 1);
		CHECK(call(nil, Mine, &accepted) == 0);
		CHECK(call(Mine, nil, &accepted) == 0 && accepted == 1);
		CHECK(call(Mine, Mine, &accepted) == 0);
		/* The reply of a peer that does not qualify is refused. */
		CHECK(call(nil, Other, &accepted) == 4102);
		CHECK(call(nil, @"anchor apple", &accepted) == 4102);
		/* A listener never hands such a peer to its delegate. */
		CHECK(call(Other, nil, &accepted) == NSXPCConnectionInterrupted && accepted == 0);
		printf("PASS\n");
	}
	return 0;
}
