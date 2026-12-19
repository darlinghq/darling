/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _RemoteServiceDiscovery_H_
#define _RemoteServiceDiscovery_H_

#include <dispatch/dispatch.h>
#include <stdint.h>
#include <uuid/uuid.h>
#include <xpc/xpc.h>

#ifdef __OBJC__
@class OS_remote_device;
@class OS_remote_device_browser;
@class OS_remote_service;
typedef OS_remote_device *remote_device_t;
typedef OS_remote_device_browser *remote_device_browser_t;
typedef OS_remote_service *remote_service_t;
#else
typedef struct OS_remote_device *remote_device_t;
typedef struct OS_remote_device_browser *remote_device_browser_t;
typedef struct OS_remote_service *remote_service_t;
#endif

typedef uint32_t remote_device_type_t;
typedef uint32_t remote_device_state_t __attribute__((swift_wrapper(struct)));

typedef void (^remote_device_callback_t)(remote_device_t device);
typedef void (^remote_device_browse_handler_t)(remote_device_t device, bool present);

__BEGIN_DECLS

remote_device_t remote_device_copy_unique_of_type(remote_device_type_t type) XPC_RETURNS_RETAINED;
remote_device_t remote_device_copy_device_with_name(const char *name) XPC_RETURNS_RETAINED;
const char *remote_device_get_name(remote_device_t device);
remote_device_state_t remote_device_get_state(remote_device_t device);
uint64_t remote_device_get_xpc_remote_connection_version_flags(remote_device_t device);
void remote_device_copy_uuid(remote_device_t device, uuid_t uuid);
xpc_object_t remote_device_copy_property(remote_device_t device, const char *key) XPC_RETURNS_RETAINED;
bool remote_device_copy_internal_build(remote_device_t device);
char *remote_device_copy_os_build(remote_device_t device);
char *remote_device_copy_os_version(remote_device_t device);
char *remote_device_copy_product_type(remote_device_t device);
xpc_object_t remote_device_copy_service_names(remote_device_t device) XPC_RETURNS_RETAINED;
remote_service_t remote_device_copy_service(remote_device_t device, const char *name) XPC_RETURNS_RETAINED;

remote_device_browser_t remote_device_start_browsing(remote_device_type_t type, dispatch_queue_t queue,
    remote_device_browse_handler_t handler) XPC_RETURNS_RETAINED;
void remote_device_browser_cancel(remote_device_browser_t browser);
void remote_device_set_connected_callback(remote_device_t device, dispatch_queue_t queue,
    remote_device_callback_t callback);
void remote_device_set_disconnected_callback(remote_device_t device, dispatch_queue_t queue,
    remote_device_callback_t callback);

// Not established (the signatures are not documented); see the notes in RemoteServiceDiscovery.m.
remote_device_browser_t remote_device_start_browsing_matching(remote_device_type_t type, dispatch_queue_t queue,
    xpc_object_t matching, remote_device_browse_handler_t handler) XPC_RETURNS_RETAINED;
const char *remote_device_type_get_description(remote_device_type_t type);
int remote_control_attach_loopback(void);
int remote_control_connect_loopback(void);
int remote_control_detach_loopback(void);

const char *remote_service_get_name(remote_service_t service);
xpc_object_t remote_service_copy_properties(remote_service_t service) XPC_RETURNS_RETAINED;
int remote_service_connect_socket(remote_service_t service, int fd);
int remote_service_create_connected_socket(remote_service_t service);

// Stub: returns NULL; behaviour not established (the signature is not documented).
void *remote_service_listen_with_device(void);

__END_DECLS

#endif
