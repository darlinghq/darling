/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_host.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_HOST_H
#define LS_MACH_HOST_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>
#include <mach/host_info.h>
#include <mach/clock_types.h>

__BEGIN_DECLS
kern_return_t host_info(host_t host, host_flavor_t flavor, host_info_t host_info_out, mach_msg_type_number_t *host_info_outCnt);
kern_return_t host_get_clock_service(host_t host, clock_id_t clock_id, clock_serv_t *clock_serv);
__END_DECLS

#endif
