// SPDX-License-Identifier: GPL-3.0-only
// Client of the job calls: the in-tree libbootstrap.c and the stubs mig made from the in-tree job.defs, linked into this binary.
// It runs only under the test server (test/job_service.c). SAFETY: the real launchd must never get an id 401, 402 or 403. Before
// anything else the client asks its bootstrap port for a sentinel name that carries a nonce only the test server knows, with a
// look-up (id 404, the one call a real launchd may get), and exits 77 unless the port answers it.
#include <bootstrap_priv.h>
#include "job.h"
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { REFUSED = 77 };

static int is_machsrv(void)
{
	const char *nonce = getenv("MACHSRV_JOB_NONCE");
	mach_port_t bp = bootstrap_port, sp = MACH_PORT_NULL;
	audit_token_t tok;
	uuid_t inst;
	char name[128];
	if (!nonce || !*nonce) return puts("refused: no nonce"), 0;
	snprintf(name, sizeof name, "machsrv.test.%s", nonce);
	if (!bp) return puts("refused: no bootstrap port"), 0;
	// the generated stub, not bootstrap_look_up3: that one may go on to ask for a per-user context, which is another id
	kern_return_t kr = vproc_mig_look_up2(bp, name, &sp, &tok, 0, inst, 0);
	if (kr) return printf("refused: the bootstrap port does not know the sentinel (kr %d)\n", kr), 0;
	mach_port_deallocate(mach_task_self(), sp);
	return 1;
}

int main(void)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	if (!is_machsrv()) return REFUSED;
	// the calls of a liblaunch client; the first tests replace these
	mach_port_t p;
	kern_return_t k1 = bootstrap_check_in(bootstrap_port, "job.test.touch", &p);
	kern_return_t k2 = bootstrap_register2(bootstrap_port, "job.test.touch2", mach_task_self(), 0);
	printf("check_in %d register2 %d\n", k1, k2);
	return 0;
}
