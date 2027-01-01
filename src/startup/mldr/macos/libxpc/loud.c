// SPDX-License-Identifier: GPL-3.0-only
// What libxpc does not do in this build: everything that would make a connection, look up a service, talk to launchd or send a Mach
// message. Each of these ends the program with its name, except xpc_connection_create_mach_service, which answers NULL ("no such service",
// what CoreFoundation's CFDistributedNotification.c takes to mean "no daemon"). No Mach message leaves this library, so no service
// (also not the pasteboard service of the Mac) can be reached.
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void loud(const char *name) __attribute__((noreturn));
static void loud(const char *name)
{
	const char *a = "libxpc: ", *b = " is not available in this build (no XPC service); ending the program\n";
	(void)!write(2, a, strlen(a)); (void)!write(2, name, strlen(name)); (void)!write(2, b, strlen(b));
	abort();
}

#define STUB(n) __attribute__((visibility("default"))) void n(void) __asm__("_" #n); void n(void) { loud(#n); }

// Keep this NULL until the private bootstrap answers or refuses the com.apple.pasteboard names itself. Darling's clipboard uses the
// name of the Mac's own service, com.apple.pasteboard.1, so a real connection from here would read and change the clipboard of the
// person at this Mac. The same holds for CFPB_USE_MACH_TRANSPORT in CoreFoundation.
__attribute__((visibility("default"))) void *xpc_connection_create_mach_service(const char *name, void *targetq, unsigned long long flags)
{
	(void)name; (void)targetq; (void)flags;
	return 0;
}

STUB(xpc_connection_activate)
STUB(xpc_connection_cancel)
STUB(xpc_connection_create)
STUB(xpc_connection_create_from_endpoint)
STUB(xpc_connection_get_asid)
STUB(xpc_connection_get_audit_token)
STUB(xpc_connection_get_egid)
STUB(xpc_connection_get_euid)
STUB(xpc_connection_get_name)
STUB(xpc_connection_get_pid)
STUB(xpc_connection_resume)
STUB(xpc_connection_send_barrier)
STUB(xpc_connection_send_message)
STUB(xpc_connection_send_message_with_reply)
STUB(xpc_connection_send_message_with_reply_sync)
STUB(xpc_connection_set_event_handler)
STUB(xpc_connection_set_peer_code_signing_requirement)
STUB(xpc_connection_set_target_queue)
STUB(xpc_connection_suspend)
STUB(xpc_main)
STUB(xpc_transaction_begin)
STUB(xpc_transaction_deprecate)
STUB(xpc_transaction_end)
__attribute__((visibility("default"))) void stub__xpc_connection_peer_meets_requirement(void) __asm__("__xpc_connection_peer_meets_requirement"); void stub__xpc_connection_peer_meets_requirement(void) { loud("_xpc_connection_peer_meets_requirement"); }
STUB(xpc_fd_create)
STUB(xpc_fd_dup)
STUB(xpc_endpoint_create)
STUB(xpc_endpoint_create_bs_named)
STUB(xpc_endpoint_compare)
STUB(xpc_endpoint_copy_listener_port_4sim)
STUB(xpc_endpoint_create_mach_port_4sim)
STUB(xpc_pipe_routine_reply)
