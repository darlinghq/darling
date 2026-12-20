/* Copyright (C) 2026 Lubos Dolezel */
#ifndef DARLING_REMOTE_XPC_H
#define DARLING_REMOTE_XPC_H

#include <RemoteServiceDiscovery/RemoteServiceDiscovery.h>
#include <dispatch/dispatch.h>
#include <stdint.h>
#include <xpc/xpc.h>

#ifdef __OBJC__
#import <Foundation/NSObject.h>
@interface OS_xpc_remote_connection : NSObject <OS_xpc_object> {
@private
    struct rxpc_connection_state *_state;
}
@end
typedef OS_xpc_remote_connection *xpc_remote_connection_t;
#else
typedef struct OS_xpc_remote_connection *xpc_remote_connection_t;
#endif

__BEGIN_DECLS

xpc_remote_connection_t xpc_remote_connection_create_with_connected_fd(int fd, dispatch_queue_t queue,
    uint64_t version_flags, uint64_t connection_mode) XPC_RETURNS_RETAINED;
xpc_remote_connection_t xpc_remote_connection_create_with_remote_service(remote_service_t service,
    dispatch_queue_t queue) XPC_RETURNS_RETAINED;
void xpc_remote_connection_set_event_handler(xpc_remote_connection_t connection, xpc_handler_t handler);
void xpc_remote_connection_activate(xpc_remote_connection_t connection);
void xpc_remote_connection_cancel(xpc_remote_connection_t connection);
void xpc_remote_connection_send_message(xpc_remote_connection_t connection, xpc_object_t message);
void xpc_remote_connection_send_message_with_reply(xpc_remote_connection_t connection, xpc_object_t message,
    dispatch_queue_t reply_queue, xpc_handler_t handler);
xpc_object_t xpc_remote_connection_send_message_with_reply_sync(xpc_remote_connection_t connection,
    xpc_object_t message) XPC_RETURNS_RETAINED;

// Version flags the connection was created with (xpc_remote_connection_create_with_connected_fd), 0 for a connection
// made from a remote service.
uint64_t xpc_remote_connection_get_version_flags(xpc_remote_connection_t connection);
// Replaces the queue on which the event handler and the replies of the connection are delivered.
void xpc_remote_connection_set_target_queue(xpc_remote_connection_t connection, dispatch_queue_t queue);

// Not established (the signatures are not documented); see the notes in connection.m.
const char *xpc_remote_connection_copy_remote_address_string(xpc_remote_connection_t connection);
uint64_t xpc_remote_connection_get_remote_service_version(xpc_remote_connection_t connection);
xpc_remote_connection_t xpc_remote_connection_create_remote_service_listener(const char *name,
    dispatch_queue_t queue, uint64_t flags) XPC_RETURNS_RETAINED;
int xpc_remote_connection_create_connected_pair(xpc_remote_connection_t *first, xpc_remote_connection_t *second,
    dispatch_queue_t queue);
extern const char _xpc_type_remote_connection[];

__END_DECLS
#endif
