/* Copyright (C) 2026 Lubos Dolezel */
#ifndef DARLING_RSD_TRUSTED_ENDPOINT_H
#define DARLING_RSD_TRUSTED_ENDPOINT_H

#include <RemoteServiceDiscovery/RemoteServiceDiscovery.h>

__BEGIN_DECLS

/*
 * Takes ownership of a connected TCP socket on a tunnel authenticated by the
 * caller. Receives the peer's service catalog and registers the device for
 * in-process browsing. The peer address is also used to connect to its services.
 * Returns a retained device or NULL with errno set.
 */
remote_device_t darling_remote_device_register_endpoint(int fd, remote_device_type_t type,
    const uuid_t local_uuid) XPC_RETURNS_RETAINED;

/* Unregisters an attached device and cancels its control connection. */
void darling_remote_device_unregister_endpoint(remote_device_t device);

__END_DECLS

#endif
