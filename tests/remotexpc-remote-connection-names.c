// Copyright (C) 2026 Lubos Dolezel
//
// Programs that bind these names must be able to load: RemoteServiceDiscovery.framework exports the loopback and
// matching-browse functions and the device type description, RemoteXPC.framework exports the remote connection
// functions and the type object. The version flags of a connection are the ones it was created with, and the
// functions that are stubs (their behaviour is not established) fail or report nothing and do not crash.
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int failures;
static void check(int condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

int main(void)
{
    void *rsd = dlopen("/System/Library/PrivateFrameworks/RemoteServiceDiscovery.framework/RemoteServiceDiscovery", RTLD_NOW);
    void *rxpc = dlopen("/System/Library/PrivateFrameworks/RemoteXPC.framework/RemoteXPC", RTLD_NOW);
    if (!rsd || !rxpc) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    static const char *const rsd_names[] = {"remote_control_attach_loopback", "remote_control_connect_loopback",
        "remote_control_detach_loopback", "remote_device_start_browsing_matching", "remote_device_type_get_description", NULL};
    static const char *const rxpc_names[] = {"_xpc_type_remote_connection", "xpc_remote_connection_copy_remote_address_string",
        "xpc_remote_connection_create_connected_pair", "xpc_remote_connection_create_remote_service_listener",
        "xpc_remote_connection_get_remote_service_version", "xpc_remote_connection_get_version_flags",
        "xpc_remote_connection_set_target_queue", NULL};
    for (int i = 0; rsd_names[i]; i++)
        check(dlsym(rsd, rsd_names[i]) != NULL, rsd_names[i]);
    for (int i = 0; rxpc_names[i]; i++)
        check(dlsym(rxpc, rxpc_names[i]) != NULL, rxpc_names[i]);

    const char *(*describe)(uint32_t) = dlsym(rsd, "remote_device_type_get_description");
    int (*attach)(void) = dlsym(rsd, "remote_control_attach_loopback");
    int (*connect_loopback)(void) = dlsym(rsd, "remote_control_connect_loopback");
    void *(*browse_matching)(uint32_t, dispatch_queue_t, void *, void *) = dlsym(rsd, "remote_device_start_browsing_matching");
    check(describe && strcmp(describe(65535), "any") == 0, "the wildcard device type is described");
    check(attach && attach() == -1 && errno == ENOTSUP, "attaching the loopback device fails");
    check(connect_loopback && connect_loopback() == -1, "connecting the loopback device fails");
    check(browse_matching && browse_matching(1, NULL, NULL, NULL) == NULL, "browsing with a criterion fails");

    void *(*create)(int, dispatch_queue_t, uint64_t, uint64_t) = dlsym(rxpc, "xpc_remote_connection_create_with_connected_fd");
    uint64_t (*flags)(void *) = dlsym(rxpc, "xpc_remote_connection_get_version_flags");
    void (*set_target)(void *, dispatch_queue_t) = dlsym(rxpc, "xpc_remote_connection_set_target_queue");
    void (*cancel)(void *) = dlsym(rxpc, "xpc_remote_connection_cancel");
    int fds[2];
    check(socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0, "socketpair");
    void *connection = create ? create(fds[0], dispatch_queue_create("test", NULL), 0x1234, 0) : NULL;
    check(connection != NULL, "a connection is created from a connected descriptor");
    check(connection && flags(connection) == 0x1234, "the version flags are the ones it was created with");
    check(flags && flags(NULL) == 0, "a NULL connection has no flags");
    if (connection) {
        set_target(connection, dispatch_queue_create("target", NULL));
        set_target(connection, NULL);
        cancel(connection);
    }
    void *(*listener)(const char *, dispatch_queue_t, uint64_t) = dlsym(rxpc, "xpc_remote_connection_create_remote_service_listener");
    check(listener && listener("x", NULL, 0) == NULL, "a service listener is not provided");
    close(fds[1]);
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
