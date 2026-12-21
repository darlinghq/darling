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
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

// The server of the IOSurface "Remote" service: the service through which a process that has no
// IOSurface kernel connection of its own (such as a process in the iOS Simulator) creates, shares and
// locks surfaces. Its surfaces are ordinary IOSurface objects of the server's process, so a surface
// can be handed on to other processes of the host with IOSurfaceCreateMachPort and found there with
// IOSurfaceLookupFromMachPort.
//
// The wire protocol follows the protocol documentation published by the x86sim project
// (https://github.com/x86sim/x86sim, docs/protocols/IOSURFACE.md, commit
// 85e639c73926bd03d97c9c0ad5744fd311d945e3).
@interface IOSurfaceRemoteServer : NSObject
{
@private
	dispatch_queue_t _queue;
	void *_listener;
	// The surfaces and the clients are touched on the server's queue only: every request is handled there.
	NSMutableDictionary *_surfaces;
	NSMutableSet *_clients;
}

// Creates a server and starts it: it serves kIOSurfaceRemoteServiceName until it is stopped or released.
- (instancetype)init;

// Creates a server that answers the clients of a listener connection the caller made for the service (the
// render server of the iOS Simulator creates its own); the server sets the listener's handler and resumes
// it. options is currently unused (the caller passes an empty dictionary).
- (instancetype)initWithListener:(xpc_connection_t)listener options:(NSDictionary *)options;

// Starts (again) and stops answering requests. The server must stay alive for as long as clients use it
// (a client exits when it loses its connection).
- (void)start;
- (void)stop;

@end

// The name of the Mach service of the remote IOSurface server (a C string, as observed on macOS 26.7.3).
extern const char *kIOSurfaceRemoteServiceName;
