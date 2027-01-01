// SPDX-License-Identifier: GPL-3.0-only
// The class of XPC connections, as a type only. The real connection.m talks to launchd and the bootstrap port; here no connection can be
// made (see loud.c), so no instance exists. The class is kept so that xpc_get_type, isKindOfClass in the collections and the
// symbol _xpc_type_connection are the real ones.
#import <xpc/objects/connection.h>

XPC_CLASS_SYMBOL_DECL(connection);

OS_OBJECT_NONLAZY_CLASS
@implementation XPC_CLASS(connection)
XPC_CLASS_HEADER(connection);
@end

// The class of file descriptors, as a type only: a descriptor travels as a Mach file port, and the calls for that (fileport_makeport,
// fileport_makefd) are not in the libSystem of this build, so xpc_fd_create and xpc_fd_dup end the program with their name (loud.c).
#import <xpc/objects/fd.h>

XPC_CLASS_SYMBOL_DECL(fd);

OS_OBJECT_NONLAZY_CLASS
@implementation XPC_CLASS(fd)
XPC_CLASS_HEADER(fd);
@end

// The class of endpoints, as a type only. The real endpoint.m needs a connection to make one and calls bootstrap_look_up for a service name.
#import <xpc/objects/endpoint.h>

XPC_CLASS_SYMBOL_DECL(endpoint);

OS_OBJECT_NONLAZY_CLASS
@implementation XPC_CLASS(endpoint)
XPC_CLASS_HEADER(endpoint);
@end
