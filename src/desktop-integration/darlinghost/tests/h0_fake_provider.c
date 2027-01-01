// SPDX-License-Identifier: GPL-3.0-only
// h0_fake_provider: a squatter for dh-run's provider-identity check. h0.sh gives it to dh-run as the provider: the pid dh-run spawned only sleeps,
// and its child (spawned, so it inherits the registered triple; a fork child would not keep it) takes the service name, so the PING replies carry the wrong audit pid. (A script would not
// do: /bin/sh does not keep registered ports over its exec.)
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"
#include "dh_regport.h"
#include <spawn.h>
#include <string.h>
#include <unistd.h>
extern char **environ;

int main(int argc, char **argv)
{
	mach_port_t bs, svc;
	if (argc < 2 || strcmp(argv[1], "child")) { // the process dh-run spawned
		pid_t k; char *a[] = { argv[0], "child", NULL };
		if (posix_spawn(&k, argv[0], NULL, NULL, a, environ)) return 3;
		sleep(30);
		return 0;
	}
	if (dh_regport_take(&bs)) return 3;
	if (dh_bs_check_in(bs, "org.darlinghq.host", &svc)) return 3;
	for (union { mach_msg_header_t h; char b[256]; } q; !mach_msg(&q.h, MACH_RCV_MSG, 0, sizeof q, svc, 0, 0);) {
		dh_msg_ping_reply r = { { MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), sizeof r, q.h.msgh_remote_port, 0, 0, DH_MSG_PING_REPLY } };
		mach_msg(&r.h, MACH_SEND_MSG, sizeof r, 0, 0, 0, 0);
	}
	return 1;
}
