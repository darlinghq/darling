/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mig_errors.h for the private libSystem, written clean-room from public MIG reply layout. */
#ifndef LS_MACH_MIG_ERRORS_H
#define LS_MACH_MIG_ERRORS_H

#include <mach/message.h>
#include <mach/ndr.h>
#include <mach/mig.h>

#define MIG_TYPE_ERROR      (-300)
#define MIG_REPLY_MISMATCH  (-301)
#define MIG_REMOTE_ERROR    (-302)
#define MIG_BAD_ID          (-303)
#define MIG_BAD_ARGUMENTS   (-304)
#define MIG_NO_REPLY        (-305)
#define MIG_EXCEPTION       (-306)
#define MIG_ARRAY_TOO_LARGE (-307)
#define MIG_SERVER_DIED     (-308)
#define MIG_DESTROY_REQUEST (-309)

typedef struct {
	mach_msg_header_t Head;
	NDR_record_t NDR;
	kern_return_t RetCode;
} mig_reply_error_t;

#endif
