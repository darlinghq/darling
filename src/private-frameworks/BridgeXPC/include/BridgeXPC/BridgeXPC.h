/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BRIDGEXPC_H
#define BRIDGEXPC_H

#import <Foundation/Foundation.h>

#ifndef BRIDGEXPC_EXPORT
#define BRIDGEXPC_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and behavior unknown. */
BRIDGEXPC_EXPORT void *bridge_xpc_connection_activate(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_cancel(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_connected_pair(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_for_remote_service(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_listener_for_remote_service(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_listener_with_eos_port_number(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_listener_with_eos_service(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_listener_with_launchd_sockets(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_listener_with_port_number(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_with_eos_port_number(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_with_eos_service(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_with_fd(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_with_host_and_port_number(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_create_with_multiverse_device(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_send_barrier(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_send_message(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_set_event_handler(void);
BRIDGEXPC_EXPORT void *bridge_xpc_connection_set_target_queue(void);

BRIDGEXPC_EXPORT
@interface BridgeXPCConnection : NSObject
@end

BRIDGEXPC_EXPORT
@interface BridgeXPCListener : NSObject
@end

BRIDGEXPC_EXPORT
@interface BridgeXPCSynchronousConnection : BridgeXPCConnection
@end

BRIDGEXPC_EXPORT
@interface BridgeXPCSynchronousListener : BridgeXPCListener
@end

#endif
