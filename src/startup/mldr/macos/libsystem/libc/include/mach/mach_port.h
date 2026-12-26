/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_port.h for the private libSystem, written clean-room matching libsystem_mach.c. */
#ifndef LS_MACH_PORT_API_H
#define LS_MACH_PORT_API_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>

__BEGIN_DECLS
kern_return_t mach_port_allocate(ipc_space_t task, mach_port_right_t right, mach_port_name_t *name);
kern_return_t mach_port_deallocate(ipc_space_t task, mach_port_name_t name);
kern_return_t mach_port_mod_refs(ipc_space_t task, mach_port_name_t name, mach_port_right_t right, mach_port_delta_t delta);
kern_return_t mach_port_insert_right(ipc_space_t task, mach_port_name_t name, mach_port_t poly, mach_msg_type_name_t polyPoly);
kern_return_t mach_port_construct(ipc_space_t task, const mach_port_options_t *options, mach_port_context_t context, mach_port_name_t *name);
kern_return_t mach_port_destruct(ipc_space_t task, mach_port_name_t name, mach_port_delta_t srdelta, mach_port_context_t guard);
kern_return_t mach_port_request_notification(ipc_space_t task, mach_port_name_t name, mach_msg_id_t msgid, mach_port_mscount_t sync, mach_port_t notify, mach_msg_type_name_t notifyPoly, mach_port_t *previous);
kern_return_t mach_port_set_attributes(ipc_space_t task, mach_port_name_t name, int flavor, int *port_info, mach_msg_type_number_t port_infoCnt);
kern_return_t mach_port_get_refs(ipc_space_t task, mach_port_name_t name, mach_port_right_t right, mach_port_urefs_t *refs);
kern_return_t mach_port_type(ipc_space_t task, mach_port_name_t name, mach_port_type_t *ptype);
__END_DECLS

#endif
