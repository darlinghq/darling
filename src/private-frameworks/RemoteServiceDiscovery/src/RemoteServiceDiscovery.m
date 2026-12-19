/* Copyright (C) 2026 Lubos Dolezel */
#import <Foundation/NSArray.h>
#import <Foundation/NSObject.h>
#include <RemoteServiceDiscovery/TrustedEndpoint.h>
#include <Block.h>
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum {
    RSD_CONNECTED = 2,
    RSD_DISCONNECTED = 3,
    RSD_ANY_DEVICE = 65535,
    RSD_CONNECTION_TIMEOUT_MS = 10000,
};

typedef struct OS_xpc_remote_connection *rsd_connection_t;

static struct {
    rsd_connection_t (*create)(int, dispatch_queue_t, uint64_t, uint64_t);
    void (*set_handler)(rsd_connection_t, xpc_handler_t);
    void (*activate)(rsd_connection_t);
    void (*send)(rsd_connection_t, xpc_object_t);
    void (*cancel)(rsd_connection_t);
} transport;

@interface OS_remote_device : NSObject {
@public
    struct sockaddr_storage address;
    socklen_t address_length;
    char *name;
    uuid_t uuid;
    remote_device_type_t type;
    remote_device_state_t state;
    xpc_object_t properties;
    xpc_object_t services;
    rsd_connection_t connection;
    dispatch_queue_t connected_queue;
    dispatch_queue_t disconnected_queue;
    remote_device_callback_t connected_callback;
    remote_device_callback_t disconnected_callback;
}
@end

@interface OS_remote_device_browser : NSObject {
@public
    remote_device_type_t type;
    dispatch_queue_t queue;
    remote_device_browse_handler_t handler;
    BOOL canceled;
}
@end

@interface OS_remote_service : NSObject {
@public
    OS_remote_device *device;
    char *name;
    uint16_t port;
    xpc_object_t properties;
}
@end

@implementation OS_remote_device
- (void)dealloc
{
    if (connection)
        [(id)connection release];
    if (connected_queue)
        dispatch_release(connected_queue);
    if (disconnected_queue)
        dispatch_release(disconnected_queue);
    if (connected_callback)
        Block_release(connected_callback);
    if (disconnected_callback)
        Block_release(disconnected_callback);
    if (properties)
        xpc_release(properties);
    if (services)
        xpc_release(services);
    free(name);
    [super dealloc];
}
@end

@implementation OS_remote_device_browser
- (void)dealloc
{
    if (queue)
        dispatch_release(queue);
    if (handler)
        Block_release(handler);
    [super dealloc];
}
@end

@implementation OS_remote_service
- (void)dealloc
{
    [device release];
    free(name);
    if (properties)
        xpc_release(properties);
    [super dealloc];
}
@end

static NSMutableArray *devices;
static NSMutableArray *browsers;

static void initialize_registry(void)
{
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        devices = [NSMutableArray new];
        browsers = [NSMutableArray new];
    });
}

static void notify_browser(OS_remote_device_browser *browser, OS_remote_device *device, bool present)
{
    if (browser->type != RSD_ANY_DEVICE && browser->type != device->type)
        return;

    dispatch_async(browser->queue, ^{
        @synchronized (devices) {
            if (browser->canceled)
                return;
        }
        browser->handler(device, present);
    });
}

remote_device_t remote_device_copy_device_with_name(const char *name)
{
    if (!name) {
        errno = EINVAL;
        return nil;
    }
    initialize_registry();
    @synchronized (devices) {
        for (OS_remote_device *device in devices) {
            if (!strcmp(device->name, name))
                return [device retain];
        }
    }
    errno = ESRCH;
    return nil;
}

remote_device_t remote_device_copy_unique_of_type(remote_device_type_t type)
{
    initialize_registry();
    @synchronized (devices) {
        OS_remote_device *match = nil;
        for (OS_remote_device *device in devices) {
            if (device->type != type)
                continue;
            if (match) {
                errno = EEXIST;
                return nil;
            }
            match = device;
        }
        if (match)
            return [match retain];
    }
    errno = ESRCH;
    return nil;
}

remote_device_browser_t remote_device_start_browsing(remote_device_type_t type, dispatch_queue_t queue,
    remote_device_browse_handler_t handler)
{
    if (!handler) {
        errno = EINVAL;
        return nil;
    }
    initialize_registry();
    OS_remote_device_browser *browser = [OS_remote_device_browser new];
    browser->type = type ?: RSD_ANY_DEVICE;
    browser->handler = Block_copy(handler);
    browser->queue = dispatch_queue_create("org.darling.remoteservicediscovery.browse", DISPATCH_QUEUE_SERIAL);
    if (queue)
        dispatch_set_target_queue(browser->queue, queue);
    @synchronized (devices) {
        [browsers addObject:browser];
        for (OS_remote_device *device in devices)
            notify_browser(browser, device, true);
    }
    return browser;
}

void remote_device_browser_cancel(remote_device_browser_t browser)
{
    if (!browser)
        return;
    initialize_registry();
    @synchronized (devices) {
        browser->canceled = YES;
        [browsers removeObjectIdenticalTo:browser];
    }
}

const char *remote_device_get_name(remote_device_t device)
{
    return device ? device->name : NULL;
}

remote_device_state_t remote_device_get_state(remote_device_t device)
{
    if (!device)
        return 0;
    @synchronized (devices) {
        return device->state;
    }
}

void remote_device_copy_uuid(remote_device_t device, uuid_t uuid)
{
    if (!uuid)
        return;
    if (device)
        uuid_copy(uuid, device->uuid);
    else
        uuid_clear(uuid);
}

xpc_object_t remote_device_copy_property(remote_device_t device, const char *key)
{
    if (!device || !key)
        return NULL;
    xpc_object_t value = xpc_dictionary_get_value(device->properties, key);
    return value ? xpc_retain(value) : NULL;
}

static char *copy_string_property(remote_device_t device, const char *key)
{
    const char *value = device ? xpc_dictionary_get_string(device->properties, key) : NULL;
    return value ? strdup(value) : NULL;
}

bool remote_device_copy_internal_build(remote_device_t device)
{
    return device && xpc_dictionary_get_bool(device->properties, "AppleInternal");
}

char *remote_device_copy_os_build(remote_device_t device)
{
    return copy_string_property(device, "BuildVersion");
}

char *remote_device_copy_os_version(remote_device_t device)
{
    return copy_string_property(device, "OSVersion");
}

char *remote_device_copy_product_type(remote_device_t device)
{
    return copy_string_property(device, "ProductType");
}

uint64_t remote_device_get_xpc_remote_connection_version_flags(remote_device_t device)
{
    return device ? xpc_dictionary_get_uint64(device->properties, "RemoteXPCVersionFlags") : 0;
}

static void set_callback(dispatch_queue_t *queue, remote_device_callback_t *handler,
    dispatch_queue_t new_queue, remote_device_callback_t new_handler)
{
    if (*queue)
        dispatch_release(*queue);
    if (*handler)
        Block_release(*handler);
    *queue = NULL;
    *handler = NULL;
    if (new_handler) {
        *queue = new_queue ?: dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
        dispatch_retain(*queue);
        *handler = Block_copy(new_handler);
    }
}

void remote_device_set_connected_callback(remote_device_t device, dispatch_queue_t queue,
    remote_device_callback_t callback)
{
    if (!device)
        return;
    @synchronized (devices) {
        set_callback(&device->connected_queue, &device->connected_callback, queue, callback);
        if (callback && device->state == RSD_CONNECTED)
            dispatch_async(device->connected_queue, ^{ callback(device); });
    }
}

void remote_device_set_disconnected_callback(remote_device_t device, dispatch_queue_t queue,
    remote_device_callback_t callback)
{
    if (!device)
        return;
    @synchronized (devices) {
        set_callback(&device->disconnected_queue, &device->disconnected_callback, queue, callback);
    }
}

static uint16_t get_service_port(xpc_object_t entry)
{
    if (!entry || xpc_get_type(entry) != XPC_TYPE_DICTIONARY)
        return 0;
    xpc_object_t value = xpc_dictionary_get_value(entry, "Port");
    if (!value)
        return 0;
    uint64_t port;
    if (xpc_get_type(value) == XPC_TYPE_UINT64) {
        port = xpc_uint64_get_value(value);
    } else if (xpc_get_type(value) == XPC_TYPE_STRING) {
        const char *string = xpc_string_get_string_ptr(value);
        char *end;
        if (!string || *string < '0' || *string > '9')
            return 0;
        port = strtoull(string, &end, 10);
        if (*end)
            return 0;
    } else {
        return 0;
    }
    return port > UINT16_MAX ? 0 : (uint16_t)port;
}

xpc_object_t remote_device_copy_service_names(remote_device_t device)
{
    if (!device)
        return NULL;
    xpc_object_t names = xpc_array_create(NULL, 0);
    xpc_dictionary_apply(device->services, ^bool(const char *name, xpc_object_t entry) {
        if (get_service_port(entry))
            xpc_array_set_string(names, XPC_ARRAY_APPEND, name);
        return true;
    });
    return names;
}

remote_service_t remote_device_copy_service(remote_device_t device, const char *name)
{
    if (!device || !name) {
        errno = EINVAL;
        return nil;
    }
    xpc_object_t entry = xpc_dictionary_get_value(device->services, name);
    uint16_t port = get_service_port(entry);
    if (!port) {
        errno = ESRCH;
        return nil;
    }
    OS_remote_service *service = [OS_remote_service new];
    service->name = strdup(name);
    if (!service->name) {
        [service release];
        return nil;
    }
    service->device = [device retain];
    service->port = port;
    xpc_object_t properties = xpc_dictionary_get_value(entry, "Properties");
    service->properties = properties && xpc_get_type(properties) == XPC_TYPE_DICTIONARY ?
        xpc_retain(properties) : xpc_dictionary_create(NULL, NULL, 0);
    return service;
}

const char *remote_service_get_name(remote_service_t service)
{
    return service ? service->name : NULL;
}

xpc_object_t remote_service_copy_properties(remote_service_t service)
{
    if (!service)
        return NULL;
    xpc_object_t copy = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_apply(service->properties, ^bool(const char *key, xpc_object_t value) {
        xpc_dictionary_set_value(copy, key, value);
        return true;
    });
    return copy;
}

static int connect_bounded(int fd, const struct sockaddr *address, socklen_t length)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        return -1;

    int rc = connect(fd, address, length);
    int error = rc < 0 ? errno : 0;
    if (error == EINPROGRESS) {
        struct pollfd poll_fd = { .fd = fd, .events = POLLOUT };
        rc = poll(&poll_fd, 1, RSD_CONNECTION_TIMEOUT_MS);
        socklen_t error_length = sizeof(error);
        if (rc < 0)
            error = errno;
        else if (!rc)
            error = ETIMEDOUT;
        else if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &error_length) < 0)
            error = errno;
    }
    if (fcntl(fd, F_SETFL, flags) < 0 && !error)
        error = errno;
    if (error) {
        errno = error;
        return -1;
    }
    return 0;
}

int remote_service_connect_socket(remote_service_t service, int fd)
{
    if (!service) {
        errno = EINVAL;
        return -1;
    }
    OS_remote_device *device = service->device;
    if (remote_device_get_state(device) != RSD_CONNECTED) {
        errno = ENOTCONN;
        return -1;
    }
    struct sockaddr_storage address = device->address;
    if (address.ss_family == AF_INET6)
        ((struct sockaddr_in6 *)&address)->sin6_port = htons(service->port);
    else
        ((struct sockaddr_in *)&address)->sin_port = htons(service->port);
    return connect_bounded(fd, (const struct sockaddr *)&address, device->address_length);
}

int remote_service_create_connected_socket(remote_service_t service)
{
    if (!service) {
        errno = EINVAL;
        return -1;
    }
    int fd = socket(service->device->address.ss_family, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0)
        return -1;
    if (fcntl(fd, F_SETFD, FD_CLOEXEC) >= 0 && remote_service_connect_socket(service, fd) == 0)
        return fd;
    int error = errno;
    close(fd);
    errno = error;
    return -1;
}

static bool load_transport(void)
{
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        void *framework = RTLD_DEFAULT;
        if (!dlsym(framework, "xpc_remote_connection_create_with_connected_fd"))
            framework = dlopen("/System/Library/PrivateFrameworks/RemoteXPC.framework/Versions/A/RemoteXPC",
                RTLD_LOCAL | RTLD_LAZY);
        if (!framework)
            return;
        transport.create = dlsym(framework, "xpc_remote_connection_create_with_connected_fd");
        transport.set_handler = dlsym(framework, "xpc_remote_connection_set_event_handler");
        transport.activate = dlsym(framework, "xpc_remote_connection_activate");
        transport.send = dlsym(framework, "xpc_remote_connection_send_message");
        transport.cancel = dlsym(framework, "xpc_remote_connection_cancel");
    });
    return transport.create && transport.set_handler && transport.activate && transport.send && transport.cancel;
}

static void unregister_device(OS_remote_device *device, bool cancel)
{
    if (!device)
        return;
    @synchronized (devices) {
        if (device->state != RSD_CONNECTED)
            return;
        [device retain];
        device->state = RSD_DISCONNECTED;
        [devices removeObjectIdenticalTo:device];
        if (cancel)
            transport.cancel(device->connection);
        [(id)device->connection release];
        device->connection = NULL;
        for (OS_remote_device_browser *browser in browsers)
            notify_browser(browser, device, false);
        remote_device_callback_t callback = device->disconnected_callback;
        if (callback)
            dispatch_async(device->disconnected_queue, ^{ callback(device); });
        set_callback(&device->connected_queue, &device->connected_callback, NULL, NULL);
        set_callback(&device->disconnected_queue, &device->disconnected_callback, NULL, NULL);
        [device release];
    }
}

void darling_remote_device_unregister_endpoint(remote_device_t device)
{
    unregister_device(device, true);
}

static bool load_catalog(OS_remote_device *device, xpc_object_t message)
{
    const char *message_type = xpc_dictionary_get_string(message, "MessageType");
    if (!message_type || strcmp(message_type, "Handshake"))
        return false;
    const unsigned char *uuid = xpc_dictionary_get_uuid(message, "UUID");
    xpc_object_t properties = xpc_dictionary_get_value(message, "Properties");
    xpc_object_t services = xpc_dictionary_get_value(message, "Services");
    if (!uuid || !properties || xpc_get_type(properties) != XPC_TYPE_DICTIONARY ||
        !services || xpc_get_type(services) != XPC_TYPE_DICTIONARY)
        return false;

    const char *name = xpc_dictionary_get_string(properties, "UniqueDeviceID");
    uuid_string_t uuid_string;
    if (!name || !*name) {
        uuid_unparse(uuid, uuid_string);
        name = uuid_string;
    }
    device->name = strdup(name);
    if (!device->name)
        return false;
    uuid_copy(device->uuid, uuid);
    device->properties = xpc_retain(properties);
    device->services = xpc_retain(services);
    return true;
}

static xpc_object_t make_handshake(const uuid_t local_uuid)
{
    xpc_object_t handshake = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(handshake, "MessageType", "Handshake");
    xpc_dictionary_set_uint64(handshake, "MessagingProtocolVersion", 7);
    xpc_dictionary_set_uuid(handshake, "UUID", local_uuid);
    xpc_object_t properties = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(properties, "RemoteXPCVersionFlags", UINT64_C(0x100000000000006));
    xpc_dictionary_set_value(handshake, "Properties", properties);
    xpc_release(properties);
    xpc_object_t services = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_value(handshake, "Services", services);
    xpc_release(services);
    return handshake;
}

remote_device_t darling_remote_device_register_endpoint(int fd, remote_device_type_t type,
    const uuid_t local_uuid)
{
    struct sockaddr_storage address;
    socklen_t address_length = sizeof(address);
    if (getpeername(fd, (struct sockaddr *)&address, &address_length) < 0) {
        int error = errno;
        close(fd);
        errno = error;
        return nil;
    }
    int socket_type;
    socklen_t type_length = sizeof(socket_type);
    if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &socket_type, &type_length) < 0) {
        int error = errno;
        close(fd);
        errno = error;
        return nil;
    }
    if (socket_type != SOCK_STREAM || (address.ss_family != AF_INET && address.ss_family != AF_INET6) ||
        !local_uuid || !type) {
        close(fd);
        errno = EINVAL;
        return nil;
    }
    if (!load_transport()) {
        close(fd);
        errno = ENOSYS;
        return nil;
    }

    initialize_registry();
    dispatch_queue_t events = dispatch_queue_create("org.darling.remoteservicediscovery.endpoint",
        DISPATCH_QUEUE_SERIAL);
    rsd_connection_t connection = transport.create(fd, events, 0, 0);
    dispatch_release(events);
    if (!connection) {
        close(fd);
        errno = EIO;
        return nil;
    }

    OS_remote_device *device = [OS_remote_device new];
    device->address = address;
    device->address_length = address_length;
    device->type = type;
    dispatch_semaphore_t received = dispatch_semaphore_create(0);
    __block int error = EINPROGRESS;
    transport.set_handler(connection, ^(xpc_object_t event) {
        @synchronized (devices) {
            if (error != EINPROGRESS) {
                if (!error && xpc_get_type(event) == XPC_TYPE_ERROR)
                    unregister_device(device, false);
                return;
            }
            if (xpc_get_type(event) == XPC_TYPE_DICTIONARY && !xpc_dictionary_get_count(event))
                return;
            if (xpc_get_type(event) == XPC_TYPE_DICTIONARY && load_catalog(device, event)) {
                if (!uuid_is_null(device->uuid)) {
                    for (OS_remote_device *current in devices) {
                        if (current->type == device->type && !uuid_compare(current->uuid, device->uuid)) {
                            error = EEXIST;
                            break;
                        }
                    }
                }
                if (error != EEXIST) {
                    device->connection = (rsd_connection_t)[(id)connection retain];
                    device->state = RSD_CONNECTED;
                    [devices addObject:device];
                    for (OS_remote_device_browser *browser in browsers)
                        notify_browser(browser, device, true);
                    error = 0;
                }
            } else {
                error = xpc_get_type(event) == XPC_TYPE_ERROR ? ECONNRESET : EPROTO;
            }
            dispatch_semaphore_signal(received);
        }
    });
    transport.activate(connection);
    xpc_object_t handshake = make_handshake(local_uuid);
    transport.send(connection, handshake);
    xpc_release(handshake);

    dispatch_semaphore_wait(received, dispatch_time(DISPATCH_TIME_NOW,
        (int64_t)RSD_CONNECTION_TIMEOUT_MS * NSEC_PER_MSEC));
    int status;
    @synchronized (devices) {
        if (error == EINPROGRESS)
            error = ETIMEDOUT;
        status = error;
    }
    dispatch_release(received);
    if (status)
        transport.cancel(connection);
    [(id)connection release];
    if (status) {
        [device release];
        errno = status;
        return nil;
    }
    return device;
}

// Stub: no loopback device exists here, so attaching and connecting fail and detaching has nothing to do. The names
// are only linked by clients that can also run without the local loopback device; the signatures are not documented
// and are not established.
int remote_control_attach_loopback(void)
{
    errno = ENOTSUP;
    return -1;
}

int remote_control_connect_loopback(void)
{
    errno = ENOTSUP;
    return -1;
}

int remote_control_detach_loopback(void)
{
    return 0;
}

// Stub: browsing with a matching criterion is not provided (the form of the criterion is not established); it
// fails like a browse that cannot start. remote_device_start_browsing does browse.
remote_device_browser_t remote_device_start_browsing_matching(remote_device_type_t type, dispatch_queue_t queue,
    xpc_object_t matching, remote_device_browse_handler_t handler)
{
    (void)type;
    (void)queue;
    (void)matching;
    (void)handler;
    errno = ENOTSUP;
    return nil;
}

// Stub: only the wildcard type has a description here; the numbering of the other device types is not established.
const char *remote_device_type_get_description(remote_device_type_t type)
{
    return type == RSD_ANY_DEVICE ? "any" : "unknown";
}

// Stub: returns NULL; behaviour not established. The function is only linked by clients that serve a service over a
// device tunnel, and no device can connect to a service that is listened for here.
void *remote_service_listen_with_device(void)
{
    return NULL;
}
