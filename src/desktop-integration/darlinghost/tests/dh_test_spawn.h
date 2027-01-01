// SPDX-License-Identifier: GPL-3.0-only
// Test code only. Starts dh-provider the way spawn_grp in provider/dh_run.c does: the Mac's own bootstrap port, machsrv's service port as the
// registered triple, registered last and emptied again on every path, only descriptors 0 (/dev/null), 1 and 2 inherited, working directory /.
// Only for wire tests that run their own machsrv; the proof of the launcher are the cases through the real dh-run (tests/h0_bootstrap.sh). The
// provider's environment is the caller's here (the tests set what they need), and the provider path must be absolute. machsrv_spawn would give
// the provider machsrv's port as its bootstrap port, and dh_regport_take refuses a triple equal to that.
#ifndef DH_TEST_SPAWN_H
#define DH_TEST_SPAWN_H
#include "dh_regport.h"
#include "machsrv.h"
#include <fcntl.h>
#include <spawn.h>
extern char **environ;

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations" // addchdir_np, as in dh_run.c
// 0, or -1 if the provider was not started or the registered set could not be emptied.
static inline int dh_test_spawn_provider(struct machsrv *s, char *const argv[], pid_t *pid)
{
	posix_spawnattr_t at; posix_spawn_file_actions_t fa;
	if (posix_spawnattr_init(&at)) return -1;
	int rc = posix_spawn_file_actions_init(&fa);
	if (rc) { posix_spawnattr_destroy(&at); return -1; }
	rc = posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT) || posix_spawn_file_actions_addinherit_np(&fa, 1) || posix_spawn_file_actions_addinherit_np(&fa, 2)
	  || posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0) || posix_spawn_file_actions_addchdir_np(&fa, "/") || dh_regport_triple(s->service);
	if (!rc) rc = posix_spawn(pid, argv[0], &fa, &at, argv, environ) ? -1 : 0;
	if (dh_regport_clear()) rc = -1;
	posix_spawn_file_actions_destroy(&fa); posix_spawnattr_destroy(&at);
	return rc ? -1 : 0;
}
#pragma clang diagnostic pop
#endif
