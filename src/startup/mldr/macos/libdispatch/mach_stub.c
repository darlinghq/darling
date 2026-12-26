/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room stubs for bring-up without src/mach.c (HAVE_MACH=1, DISPATCH_ALLOCATOR=0).
 * 1) 16 intra-libdispatch symbols normally provided by src/mach.c.
 * 2) 7 hidden Mach-API fallbacks not yet exported by private libSystem.B.dylib;
 *    hidden visibility prevents leaking fake libSystem symbols from libdispatch.dylib. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <mach/kern_return.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/message.h>
#include <mach/port.h>
#include <mach/vm_map.h>

#define LS_HIDDEN __attribute__((visibility("hidden")))

/* --- 16 stubs for uncompiled src/mach.c --- */
void _dispatch_mach_activate(void *dm) { (void)dm; }
void _dispatch_mach_barrier_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
size_t _dispatch_mach_debug(void *dm, char *buf, size_t bufsiz) { (void)dm; if (buf && bufsiz) buf[0] = '\0'; return 0; }
/* Bring-up no-ops: src/mach.c is uncompiled, so mach/mach_msg objects are never created. */
void _dispatch_mach_dispose(void *dm, bool *allow_free) { (void)dm; (void)allow_free; }
void _dispatch_mach_invoke(void *dm, void *dic, uint32_t flags) { (void)dm; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_ipc_handoff_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_merge_msg(void *du, uint32_t flags, void *msg, uint32_t msgsz, unsigned long msg_pp, unsigned long ovr_pp) { (void)du; (void)flags; (void)msg; (void)msgsz; (void)msg_pp; (void)ovr_pp; __builtin_trap(); }
void _dispatch_mach_msg_async_reply_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
size_t _dispatch_mach_msg_debug(void *dmsg, char *buf, size_t bufsiz) { (void)dmsg; if (buf && bufsiz) buf[0] = '\0'; return 0; }
/* Bring-up no-op: src/mach.c is uncompiled, so mach_msg objects are never created. */
void _dispatch_mach_msg_dispose(void *dmsg, bool *allow_free) { (void)dmsg; (void)allow_free; }
void _dispatch_mach_msg_invoke(void *dmsg, void *dic, uint32_t flags) { (void)dmsg; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_notification_merge_evt(void *du, uint32_t flags, uintptr_t data, unsigned long pp) { (void)du; (void)flags; (void)data; (void)pp; }
void _dispatch_mach_reply_merge_msg(void *du, uint32_t flags, void *msg, uint32_t msgsz, unsigned long msg_pp, unsigned long ovr_pp) { (void)du; (void)flags; (void)msg; (void)msgsz; (void)msg_pp; (void)ovr_pp; __builtin_trap(); }
void _dispatch_mach_send_barrier_drain_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_wakeup(void *dm, uint32_t qos, uint32_t flags) { (void)dm; (void)qos; (void)flags; }
void _dispatch_xpc_sigterm_merge_evt(void *du, uint32_t flags, uintptr_t data, unsigned long pp) { (void)du; (void)flags; (void)data; (void)pp; }

/* --- 7 hidden Mach-API fallbacks not yet in private libSystem.B.dylib --- */
LS_HIDDEN kern_return_t
host_get_special_port(mach_port_t host, int node, int which, mach_port_t *port)
{
	(void)host; (void)node; (void)which;
	if (port) {
		*port = MACH_PORT_NULL;
	}
	return KERN_INVALID_ARGUMENT;
}

LS_HIDDEN kern_return_t
host_request_notification(mach_port_t host, int notify_type, mach_port_t notify_port)
{
	(void)host; (void)notify_type; (void)notify_port;
	return KERN_NOT_SUPPORTED;
}

LS_HIDDEN kern_return_t
mach_port_request_notification(mach_port_t task, mach_port_t name, int msgid,
		mach_port_mscount_t sync, mach_port_t notify, mach_msg_type_name_t notify_poly,
		mach_port_t *previous)
{
	(void)task; (void)name; (void)msgid; (void)sync; (void)notify; (void)notify_poly;
	if (previous) {
		*previous = MACH_PORT_NULL;
	}
	return KERN_NOT_SUPPORTED;
}

LS_HIDDEN void
mach_msg_destroy(mach_msg_header_t *msg)
{
	/* Bring-up no-op: may leak rights/OOL if an event_kevent Mach notification path fires. */
	(void)msg;
}

LS_HIDDEN kern_return_t
mach_make_memory_entry_64(mach_port_t target_task, memory_object_size_t *size,
		mach_vm_offset_t offset, vm_prot_t permission, mach_port_t *object_handle,
		mach_port_t parent_entry)
{
	(void)target_task; (void)size; (void)offset; (void)permission; (void)parent_entry;
	if (object_handle) {
		*object_handle = MACH_PORT_NULL;
	}
	return KERN_NOT_SUPPORTED;
}

LS_HIDDEN kern_return_t
mach_vm_allocate(mach_port_t target, mach_vm_address_t *address, mach_vm_size_t size, int flags)
{
	if (!address) {
		return KERN_INVALID_ARGUMENT;
	}
	vm_address_t addr = (vm_address_t)*address;
	kern_return_t kr = vm_allocate(target, &addr, (vm_size_t)size, flags);
	*address = (mach_vm_address_t)addr;
	return kr;
}

LS_HIDDEN kern_return_t
mach_vm_deallocate(mach_port_t target, mach_vm_address_t address, mach_vm_size_t size)
{
	return vm_deallocate(target, (vm_address_t)address, (vm_size_t)size);
}
