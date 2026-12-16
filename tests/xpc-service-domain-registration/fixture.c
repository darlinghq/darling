/* Copyright (C) 2026 Lubos Dolezel */
#include <stdio.h>
#include <unistd.h>
#include <xpc/xpc.h>

#define RELAY "org.darling.tests.xpc-siblings.relay"
#define ECHO "org.darling.tests.xpc-siblings.echo"
#ifdef RELAY_SERVICE
extern void xpc_add_bundle(const char *path, unsigned int flags);
#endif
#if !defined(RELAY_SERVICE) && !defined(ECHO_SERVICE)
static const char *additional_bundle;
#endif

#ifndef ECHO_SERVICE
#include <uuid/uuid.h>
extern void xpc_connection_set_instance(xpc_connection_t, uuid_t);

static bool ask(const char *service)
{
    xpc_connection_t connection = xpc_connection_create(service, NULL);
    uuid_t instance = {0x33, 0x5d, 0x27, 0x82, 0x4e, 0xc3, 0x40, 0x1d,
                       0xb9, 0x70, 0x55, 0x38, 0x30, 0x15, 0x62, 0x2a};
    xpc_connection_set_instance(connection, instance);
    xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {
        (void)event;
    });
    xpc_connection_resume(connection);
    xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
#if !defined(RELAY_SERVICE) && !defined(ECHO_SERVICE)
    if (additional_bundle)
        xpc_dictionary_set_string(request, "bundle_path", additional_bundle);
#endif
    xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, request);
    bool result = reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY &&
                  xpc_dictionary_get_bool(reply, "echo");
    if (reply)
        xpc_release(reply);
    xpc_release(request);
    xpc_connection_cancel(connection);
    xpc_release(connection);
    return result;
}
#endif

#if defined(RELAY_SERVICE) || defined(ECHO_SERVICE)
static void accept_peer(xpc_connection_t peer)
{
    xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {
        if (xpc_get_type(event) != XPC_TYPE_DICTIONARY)
            return;
        xpc_object_t reply = xpc_dictionary_create_reply(event);
        if (!reply)
            return;
#ifdef RELAY_SERVICE
        const char *bundle_path = xpc_dictionary_get_string(event, "bundle_path");
        if (bundle_path)
            xpc_add_bundle(bundle_path, 0);
        bool echoed = ask(ECHO);
#else
        bool echoed = true;
#endif
        xpc_dictionary_set_bool(reply, "echo", echoed);
        xpc_connection_send_message(peer, reply);
        xpc_release(reply);
    });
    xpc_connection_resume(peer);
}
#endif

int main(int argc, char **argv)
{
#if defined(RELAY_SERVICE) || defined(ECHO_SERVICE)
    (void)argc;
    (void)argv;
    xpc_main(accept_peer);
#else
    if (argc > 1)
        additional_bundle = argv[1];
    alarm(12);
    bool direct = ask(ECHO);
    bool sibling = ask(RELAY);
    printf("direct=%d sibling=%d\n", direct, sibling);
    return (direct && sibling == (additional_bundle != NULL)) ? 0 : 1;
#endif
}
