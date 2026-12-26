/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach notify.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_NOTIFY_H
#define LS_MACH_NOTIFY_H

#include <mach/message.h>
#include <mach/mig_errors.h>

#define MACH_NOTIFY_LAST (MACH_NOTIFY_FIRST + 015)

typedef struct {
	mach_msg_header_t not_header;
	NDR_record_t NDR;
	mach_port_name_t not_port;
	mach_msg_trailer_t trailer;
} mach_dead_name_notification_t;

typedef struct {
	mach_msg_header_t not_header;
	NDR_record_t NDR;
	mach_port_mscount_t not_count;
	mach_msg_trailer_t trailer;
} mach_no_senders_notification_t;

typedef struct {
	mach_msg_header_t not_header;
	NDR_record_t NDR;
	mach_port_name_t not_port;
	mach_msg_trailer_t trailer;
} mach_send_possible_notification_t;

#endif
