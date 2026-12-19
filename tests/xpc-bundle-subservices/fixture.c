/* Copyright (C) 2026 Lubos Dolezel */
#include <stdio.h>
#include <unistd.h>
#include <uuid/uuid.h>
#include <xpc/xpc.h>

#define SERVICE "org.darling.tests.xpc-bundle-subservices.echo"
#define SUBSERVICE SERVICE ".bootstrap"

#ifdef ECHO_SERVICE
static void accept_peer(xpc_connection_t peer)
{
    xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {
        if (xpc_get_type(event) != XPC_TYPE_DICTIONARY)
            return;
        xpc_object_t reply = xpc_dictionary_create_reply(event);
        if (!reply)
            return;
        xpc_dictionary_set_int64(reply, "pid", getpid());
        xpc_connection_send_message(peer, reply);
        xpc_release(reply);
    });
    xpc_connection_activate(peer);
}

int main(void)
{
    xpc_connection_t subservice = xpc_connection_create_mach_service(
        SUBSERVICE, NULL, XPC_CONNECTION_MACH_SERVICE_LISTENER);
    xpc_connection_set_event_handler(subservice, ^(xpc_object_t event) {
        if (xpc_get_type(event) == XPC_TYPE_CONNECTION)
            accept_peer((xpc_connection_t)event);
    });
    xpc_connection_activate(subservice);
    xpc_main(accept_peer);
}
#else
extern void xpc_connection_set_instance(xpc_connection_t, uuid_t);

static pid_t ask(const char *service, uuid_t instance)
{
    xpc_connection_t connection = xpc_connection_create(service, NULL);
    xpc_connection_set_instance(connection, instance);
    xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {
        (void)event;
    });
    xpc_connection_activate(connection);
    xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
    xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, request);
    pid_t pid = reply && xpc_get_type(reply) == XPC_TYPE_DICTIONARY
        ? (pid_t)xpc_dictionary_get_int64(reply, "pid") : 0;
    if (reply)
        xpc_release(reply);
    xpc_release(request);
    xpc_connection_cancel(connection);
    xpc_release(connection);
    return pid;
}

int main(void)
{
    alarm(12);
    uuid_t first = {0x33, 0x5d, 0x27, 0x82, 0x4e, 0xc3, 0x40, 0x1d,
                    0xb9, 0x70, 0x55, 0x38, 0x30, 0x15, 0x62, 0x2a};
    uuid_t second = {0x33, 0x5d, 0x27, 0x82, 0x4e, 0xc3, 0x40, 0x1d,
                     0xb9, 0x70, 0x55, 0x38, 0x30, 0x15, 0x62, 0x2b};
    pid_t first_main = ask(SERVICE, first);
    pid_t first_subservice = ask(SUBSERVICE, first);
    pid_t second_subservice = ask(SUBSERVICE, second);
    pid_t second_main = ask(SERVICE, second);
    pid_t undeclared = ask(SERVICE ".undeclared", first);
    printf("instance-one=%d/%d instance-two=%d/%d undeclared=%d\n",
           first_main, first_subservice, second_main, second_subservice, undeclared);
    return first_main > 0 && first_subservice == first_main &&
        second_main > 0 && second_subservice == second_main &&
        first_main != second_main && undeclared == 0 ? 0 : 1;
}
#endif
