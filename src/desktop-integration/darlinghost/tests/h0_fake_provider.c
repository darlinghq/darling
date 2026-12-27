// SPDX-License-Identifier: GPL-3.0-only
// h0_fake_provider: a squatter for dh-run's provider-identity check. h0.sh starts it from the "provider" script dh-run spawns, so it
// holds the service name but is not the pid dh-run spawned: its PING replies carry the wrong audit pid.
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"

int main(void)
{
	mach_port_t bs, svc;
	task_get_special_port(mach_task_self(), TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_check_in(bs, "org.darlinghq.host", &svc)) return 3;
	for (union { mach_msg_header_t h; char b[256]; } q; !mach_msg(&q.h, MACH_RCV_MSG, 0, sizeof q, svc, 0, 0);) {
		dh_msg_ping_reply r = { { MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), sizeof r, q.h.msgh_remote_port, 0, 0, DH_MSG_PING_REPLY } };
		mach_msg(&r.h, MACH_SEND_MSG, sizeof r, 0, 0, 0, 0);
	}
	return 1;
}
