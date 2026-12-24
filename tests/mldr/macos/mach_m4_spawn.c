// SPDX-License-Identifier: GPL-3.0-only
// Host child of machsrv --run for Mach M4: spawns private-libSystem guests using
// default posix_spawn (NULL attr), explicit posix_spawnattr_setspecialport_np,
// fork+execv, and an isolated dummy bootstrap port (negative).
// Usage: mach_m4_spawn <svc_name> <launch> <root> <dyld> <guest_path>
#include <errno.h>
#include <mach/mach.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

enum spawn_mode { SM_PLAIN, SM_ATTR, SM_FORK };

static int run_child(const char *label, enum spawn_mode mode, const char *svc, const char *launch,
                     const char *root, const char *dyld, const char *guest,
                     const char *guest_mode, const char *tag, mach_port_t port_override)
{
	char *cargv[10];
	int i = 0;
	cargv[i++] = (char *)launch;
	cargv[i++] = "--root";
	cargv[i++] = (char *)root;
	cargv[i++] = (char *)dyld;
	cargv[i++] = (char *)guest;
	cargv[i++] = (char *)guest_mode;
	cargv[i++] = (char *)svc;
	if (tag) cargv[i++] = (char *)tag;
	cargv[i] = NULL;

	pid_t pid = -1;
	int rc = 0;
	if (mode == SM_PLAIN) {
		rc = posix_spawn(&pid, launch, NULL, NULL, cargv, environ);
	} else if (mode == SM_ATTR) {
		posix_spawnattr_t at;
		if ((rc = posix_spawnattr_init(&at)) == 0) {
			rc = posix_spawnattr_setspecialport_np(&at, port_override, TASK_BOOTSTRAP_PORT);
			if (!rc) rc = posix_spawn(&pid, launch, NULL, &at, cargv, environ);
			posix_spawnattr_destroy(&at);
		}
	} else {
		pid = fork();
		if (pid == 0) {
			execv(launch, cargv);
			_exit(127);
		}
		if (pid < 0) rc = errno;
	}
	if (rc) {
		printf("%s_spawn_err=0x%x\n", label, rc);
		fflush(stdout);
		return 1;
	}
	int st = 0;
	while (waitpid(pid, &st, 0) < 0) {
		if (errno != EINTR) return 2;
	}
	int exit_rc = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
	printf("%s_rc=0x%x\n", label, exit_rc);
	fflush(stdout);
	return exit_rc;
}

int main(int argc, char **argv)
{
	if (argc != 6) {
		fprintf(stderr, "usage: mach_m4_spawn <svc_name> <launch> <root> <dyld> <guest_path>\n");
		return 2;
	}
	const char *svc = argv[1], *launch = argv[2], *root = argv[3], *dyld = argv[4], *guest = argv[5];
	mach_port_t self = mach_task_self(), bs = MACH_PORT_NULL, dummy = MACH_PORT_NULL;
	if (task_get_special_port(self, TASK_BOOTSTRAP_PORT, &bs) || !bs) {
		fprintf(stderr, "mach_m4_spawn: cannot read TASK_BOOTSTRAP_PORT\n");
		return 3;
	}
	int r1 = run_child("plain", SM_PLAIN, svc, launch, root, dyld, guest, "client", "4d340001", MACH_PORT_NULL);
	int r2 = run_child("attr", SM_ATTR, svc, launch, root, dyld, guest, "client", "4d340002", bs);

	if (mach_port_allocate(self, MACH_PORT_RIGHT_RECEIVE, &dummy)) {
		mach_port_deallocate(self, bs);
		fprintf(stderr, "mach_m4_spawn: cannot allocate dummy port\n");
		return 4;
	}
	if (mach_port_insert_right(self, dummy, dummy, MACH_MSG_TYPE_MAKE_SEND)) {
		mach_port_mod_refs(self, dummy, MACH_PORT_RIGHT_RECEIVE, -1);
		mach_port_deallocate(self, bs);
		fprintf(stderr, "mach_m4_spawn: cannot insert dummy send right\n");
		return 4;
	}
	/* Run isolated while the sibling server is still alive and registered in machsrv. */
	int r3 = run_child("isolated", SM_ATTR, svc, launch, root, dyld, guest, "isolated", NULL, dummy);
	mach_port_deallocate(self, dummy);
	mach_port_mod_refs(self, dummy, MACH_PORT_RIGHT_RECEIVE, -1);

	int r4 = run_child("fork", SM_FORK, svc, launch, root, dyld, guest, "client", "4d340003", MACH_PORT_NULL);
	mach_port_deallocate(self, bs);
	return (r1 || r2 || r3 || r4) ? 1 : 0;
}
