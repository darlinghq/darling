/* Copyright (C) 2026 Lubos Dolezel */
#import <Foundation/NSObject.h>
#include <RemoteServiceDiscovery/TrustedEndpoint.h>
#include <RemoteXPC/RemoteXPC.h>
#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char service_name[] = "org.darling.remoteservicediscovery.test";
static const char device_name[] = "rsd-fixture";
static const uuid_t device_uuid = { 0x9b, 0x40, 0x10, 0x45, 0x5e, 0x40, 0x46, 0xc3,
    0xb5, 0x58, 0xdd, 0xab, 0x42, 0x54, 0x54, 0x47 };

static int make_listener(struct sockaddr_in *address)
{
    *address = (struct sockaddr_in) {
        .sin_len = sizeof(*address),
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
    };
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    assert(listener >= 0);
    assert(bind(listener, (const struct sockaddr *)address, sizeof(*address)) == 0);
    assert(listen(listener, 4) == 0);
    socklen_t length = sizeof(*address);
    assert(getsockname(listener, (struct sockaddr *)address, &length) == 0);
    return listener;
}

static int accept_connection(int listener)
{
    struct pollfd fd = { .fd = listener, .events = POLLIN };
    assert(poll(&fd, 1, 2000) == 1);
    int socket = accept(listener, NULL, NULL);
    assert(socket >= 0);
    return socket;
}

static void wait_event(dispatch_semaphore_t event)
{
    assert(dispatch_semaphore_wait(event, dispatch_time(DISPATCH_TIME_NOW, 3000000000)) == 0);
}

static xpc_object_t make_catalog(uint16_t port)
{
    xpc_object_t catalog = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(catalog, "MessageType", "Handshake");
    xpc_dictionary_set_uint64(catalog, "MessagingProtocolVersion", 7);
    xpc_dictionary_set_uuid(catalog, "UUID", device_uuid);

    xpc_object_t properties = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(properties, "UniqueDeviceID", device_name);
    xpc_dictionary_set_bool(properties, "AppleInternal", true);
    xpc_dictionary_set_string(properties, "ProductType", "DarlingFixture1,1");
    xpc_dictionary_set_string(properties, "OSVersion", "1.0");
    xpc_dictionary_set_string(properties, "BuildVersion", "1234");
    xpc_dictionary_set_uint64(properties, "RemoteXPCVersionFlags", UINT64_C(0x100000000000006));
    xpc_dictionary_set_value(catalog, "Properties", properties);
    xpc_release(properties);

    xpc_object_t services = xpc_dictionary_create(NULL, NULL, 0);
    xpc_object_t entry = xpc_dictionary_create(NULL, NULL, 0);
    char port_string[6];
    snprintf(port_string, sizeof(port_string), "%u", port);
    xpc_dictionary_set_string(entry, "Port", port_string);
    xpc_object_t service_properties = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_bool(service_properties, "UsesRemoteXPC", true);
    xpc_dictionary_set_value(entry, "Properties", service_properties);
    xpc_release(service_properties);
    xpc_dictionary_set_value(services, service_name, entry);
    xpc_release(entry);

    xpc_object_t malformed = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(malformed, "Port", 65536);
    xpc_dictionary_set_value(services, "invalid", malformed);
    xpc_release(malformed);
    xpc_dictionary_set_value(catalog, "Services", services);
    xpc_release(services);
    return catalog;
}

int main(void)
{
    @autoreleasepool {
        errno = 0;
        assert(!remote_device_copy_unique_of_type(10) && errno == ESRCH);

        dispatch_queue_t queue = dispatch_queue_create("org.darling.rsdfixture", DISPATCH_QUEUE_SERIAL);
        dispatch_semaphore_t added = dispatch_semaphore_create(0);
        dispatch_semaphore_t removed = dispatch_semaphore_create(0);
        dispatch_semaphore_t disconnected = dispatch_semaphore_create(0);
        remote_device_browser_t browser = remote_device_start_browsing(10, queue,
            ^(remote_device_t device, bool present) {
                assert(!strcmp(remote_device_get_name(device), device_name));
                dispatch_semaphore_signal(present ? added : removed);
            });
        assert(browser);

        struct sockaddr_in service_address;
        int service_listener = make_listener(&service_address);
        struct sockaddr_in catalog_address;
        int catalog_listener = make_listener(&catalog_address);
        int catalog_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        assert(catalog_fd >= 0);
        assert(connect(catalog_fd, (const struct sockaddr *)&catalog_address, sizeof(catalog_address)) == 0);
        xpc_remote_connection_t catalog_peer = xpc_remote_connection_create_with_connected_fd(
            accept_connection(catalog_listener), queue, 0, 1);
        assert(catalog_peer);
        close(catalog_listener);
        xpc_object_t catalog = make_catalog(ntohs(service_address.sin_port));
        uuid_t local_uuid;
        uuid_generate_random(local_uuid);
        xpc_remote_connection_set_event_handler(catalog_peer, ^(xpc_object_t message) {
            if (xpc_get_type(message) != XPC_TYPE_DICTIONARY || !xpc_dictionary_get_count(message))
                return;
            assert(!strcmp(xpc_dictionary_get_string(message, "MessageType"), "Handshake"));
            assert(xpc_dictionary_get_uint64(message, "MessagingProtocolVersion") == 7);
            assert(xpc_dictionary_get_uuid(message, "UUID"));
            xpc_remote_connection_send_message(catalog_peer, catalog);
        });
        xpc_remote_connection_activate(catalog_peer);
        remote_device_t device = darling_remote_device_register_endpoint(catalog_fd, 10, local_uuid);
        assert(device);
        wait_event(added);
        assert(remote_device_get_state(device) == 2);
        assert(remote_device_copy_internal_build(device));
        uuid_t found_uuid;
        remote_device_copy_uuid(device, found_uuid);
        assert(uuid_compare(found_uuid, device_uuid) == 0);
        assert(remote_device_get_xpc_remote_connection_version_flags(device) == UINT64_C(0x100000000000006));
        char *type = remote_device_copy_product_type(device);
        assert(type && !strcmp(type, "DarlingFixture1,1"));
        free(type);

        remote_device_t by_name = remote_device_copy_device_with_name(device_name);
        remote_device_t by_type = remote_device_copy_unique_of_type(10);
        assert(by_name == device && by_type == device);
        [by_name release];
        [by_type release];

        xpc_object_t names = remote_device_copy_service_names(device);
        assert(xpc_array_get_count(names) == 1 && !strcmp(xpc_array_get_string(names, 0), service_name));
        assert(!remote_device_copy_service(device, "invalid"));
        xpc_release(names);
        remote_service_t service = remote_device_copy_service(device, service_name);
        assert(service && !strcmp(remote_service_get_name(service), service_name));

        dispatch_semaphore_t connected = dispatch_semaphore_create(0);
        remote_device_set_connected_callback(device, queue, ^(remote_device_t found) {
            assert(found == device);
            dispatch_semaphore_signal(connected);
        });
        wait_event(connected);

        xpc_remote_connection_t client = xpc_remote_connection_create_with_remote_service(service, queue);
        assert(client);
        xpc_remote_connection_activate(client);
        xpc_remote_connection_t server = xpc_remote_connection_create_with_connected_fd(
            accept_connection(service_listener), queue, 0, 1);
        assert(server);
        close(service_listener);
        xpc_remote_connection_set_event_handler(server, ^(xpc_object_t message) {
            if (xpc_get_type(message) != XPC_TYPE_DICTIONARY || !xpc_dictionary_get_count(message))
                return;
            xpc_object_t reply = xpc_dictionary_create_reply(message);
            assert(reply);
            xpc_dictionary_set_string(reply, "value", xpc_dictionary_get_string(message, "value"));
            xpc_remote_connection_send_message(server, reply);
            xpc_release(reply);
        });
        xpc_remote_connection_activate(server);

        xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(request, "value", "service socket round trip");
        dispatch_semaphore_t replied = dispatch_semaphore_create(0);
        xpc_remote_connection_send_message_with_reply(client, request, queue, ^(xpc_object_t reply) {
            assert(xpc_get_type(reply) == XPC_TYPE_DICTIONARY);
            assert(!strcmp(xpc_dictionary_get_string(reply, "value"), "service socket round trip"));
            dispatch_semaphore_signal(replied);
        });
        wait_event(replied);
        xpc_release(request);
        xpc_remote_connection_cancel(client);
        xpc_remote_connection_cancel(server);
        [client release];
        [server release];

        remote_device_set_disconnected_callback(device, queue, ^(remote_device_t found) {
            assert(found == device);
            dispatch_semaphore_signal(disconnected);
        });
        xpc_remote_connection_cancel(catalog_peer);
        wait_event(disconnected);
        wait_event(removed);
        assert(remote_device_get_state(device) != 2);
        assert(!remote_device_copy_device_with_name(device_name) && errno == ESRCH);
        assert(remote_service_create_connected_socket(service) < 0 && errno == ENOTCONN);
        remote_device_browser_cancel(browser);

        [service release];
        [device release];
        [browser release];
        [catalog_peer release];
        xpc_release(catalog);
        dispatch_release(added);
        dispatch_release(removed);
        dispatch_release(connected);
        dispatch_release(disconnected);
        dispatch_release(replied);
        dispatch_release(queue);
    }
    puts("PASS: RSD browse, handshake, service lookup, real RemoteXPC request/reply, and disconnect");
    return 0;
}
