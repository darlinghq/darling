/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BridgeXPC/BridgeXPC.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "BridgeXPC.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: presence-only in Rung 4 probe; return NULL without modifying errno. */
#define BXPC_STUB_FN(fn) BRIDGEXPC_EXPORT void *fn(void) { return NULL; }
BXPC_STUB_FN(bridge_xpc_connection_activate)
BXPC_STUB_FN(bridge_xpc_connection_cancel)
BXPC_STUB_FN(bridge_xpc_connection_create_connected_pair)
BXPC_STUB_FN(bridge_xpc_connection_create_for_remote_service)
BXPC_STUB_FN(bridge_xpc_connection_create_listener_for_remote_service)
BXPC_STUB_FN(bridge_xpc_connection_create_listener_with_eos_port_number)
BXPC_STUB_FN(bridge_xpc_connection_create_listener_with_eos_service)
BXPC_STUB_FN(bridge_xpc_connection_create_listener_with_launchd_sockets)
BXPC_STUB_FN(bridge_xpc_connection_create_listener_with_port_number)
BXPC_STUB_FN(bridge_xpc_connection_create_with_eos_port_number)
BXPC_STUB_FN(bridge_xpc_connection_create_with_eos_service)
BXPC_STUB_FN(bridge_xpc_connection_create_with_fd)
BXPC_STUB_FN(bridge_xpc_connection_create_with_host_and_port_number)
BXPC_STUB_FN(bridge_xpc_connection_create_with_multiverse_device)
BXPC_STUB_FN(bridge_xpc_connection_send_barrier)
BXPC_STUB_FN(bridge_xpc_connection_send_message)
BXPC_STUB_FN(bridge_xpc_connection_set_event_handler)
BXPC_STUB_FN(bridge_xpc_connection_set_target_queue)
#undef BXPC_STUB_FN

static inline void BridgeXPCForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define BXPC_FWD_CLASS(Cls) \
	BRIDGEXPC_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { BridgeXPCForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { BridgeXPCForwardInvocation(self, inv); } \
	@end

BXPC_FWD_CLASS(BridgeXPCConnection)
BXPC_FWD_CLASS(BridgeXPCListener)
BXPC_FWD_CLASS(BridgeXPCSynchronousConnection)
BXPC_FWD_CLASS(BridgeXPCSynchronousListener)

#undef BXPC_FWD_CLASS
