// SPDX-License-Identifier: GPL-3.0-only
// h0_once_provider: a provider for dh-run that checks in, answers one PING and ends at once, so dh-run finds its provider gone before it starts the guest.
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"
#include "dh_regport.h"
#include <unistd.h>

int main(void)
{
	mach_port_t bs, svc;
	if (dh_regport_take(&bs) || dh_bs_check_in(bs, "org.darlinghq.host", &svc)) return 3;
	union { mach_msg_header_t h; char b[256]; } q;
	if (mach_msg(&q.h, MACH_RCV_MSG, 0, sizeof q, svc, 0, 0)) return 3;
	dh_msg_ping_reply r = { { MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), sizeof r, q.h.msgh_remote_port, 0, 0, DH_MSG_PING_REPLY } };
	mach_msg(&r.h, MACH_SEND_MSG, sizeof r, 0, 0, 0, 0);
	return 0;
}
