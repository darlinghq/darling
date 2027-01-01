// SPDX-License-Identifier: GPL-3.0-only
// h0_boot_probe, for h0.sh:
//   (no argument)       prints what a guest or a driver of dh-run sees of the Mac's bootstrap: regs = usable registered ports of this process,
//                       host = 1 if a look-up of a Mac service reaches launchd, on the bootstrap port or on ANY registered port taken as a bootstrap
//                       port (0 with machsrv as the bootstrap port and nothing registered)
//   --clean [NAME=VALUE | +NAME=VALUE]... CMD...   clears the registered ports, sets the variables (+ adds another entry of the name: duplicates) (a launcher written in sh or perl would lose every DYLD_ one), then
//                       execs CMD (a clean start for dh-run or dh-provider)
//   --set-dead CMD...   the launcher's triple of a port that is dead, as when dh-run died before the provider checked in; runs CMD as a child, returns its exit status
//   --starter PIDFILE CMD...   starts CMD suspended (it inherits the registered set), writes its pid to PIDFILE and exits at once: CMD then has no living parent
//   --set CMD...        registers one fresh port of our own, then runs CMD as a child (it inherits the set; an exec would not) and waits
//   --set-boot3 CMD...  the same with the Mac's own bootstrap port in all three slots (the provider must not take that for the launcher's triple)
//   --set-boot CMD...   the same with the Mac's own bootstrap port in slot 0, as a shell has it: a look-up on it reaches launchd
#include "dh_regport.h"
#include <servers/bootstrap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;

int main(int argc, char **argv)
{
	if (argc > 4 && !strcmp(argv[1], "--starter")) {
		posix_spawnattr_t at; pid_t pid; FILE *f;
		if (posix_spawnattr_init(&at) || posix_spawnattr_setflags(&at, POSIX_SPAWN_START_SUSPENDED) || posix_spawn(&pid, argv[3], NULL, &at, argv + 3, environ)) return 2;
		if (!(f = fopen(argv[2], "w"))) return 2;
		fprintf(f, "%d\n", pid); fclose(f);
		return 0;
	}
	if (argc > 2 && (!strcmp(argv[1], "--clean") || !strcmp(argv[1], "--set") || !strcmp(argv[1], "--set-boot") || !strcmp(argv[1], "--set-boot3") || !strcmp(argv[1], "--set-dead"))) {
		mach_port_t own = MACH_PORT_NULL;
		char *extra[100]; int nx = 0;
		int a = 2;
		if (!strcmp(argv[1], "--clean")) while (a < argc - 1 && argv[a][0] != '/' && strchr(argv[a], '=')) {
			if (argv[a][0] == '+') { extra[nx++] = argv[a++] + 1; continue; }
			char *v = strdup(argv[a]); *strchr(v, '=') = 0; setenv(v, argv[a] + strlen(v) + 1, 1); free(v); a++;
		}
		if (!strcmp(argv[1], "--set")) {
			if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &own) || mach_port_insert_right(mach_task_self(), own, own, MACH_MSG_TYPE_MAKE_SEND)) return 2;
			if (mach_ports_register(mach_task_self(), &own, 1)) return 2;
		} else if (!strcmp(argv[1], "--set-dead")) {
			mach_port_t t[3];
			if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &own) || mach_port_insert_right(mach_task_self(), own, own, MACH_MSG_TYPE_MAKE_SEND)) return 2;
			t[0] = t[1] = t[2] = own;
			if (mach_ports_register(mach_task_self(), t, 3) || mach_port_mod_refs(mach_task_self(), own, MACH_PORT_RIGHT_RECEIVE, -1)) return 2; // the name stays as a dead name
		} else if (!strcmp(argv[1], "--set-boot") || !strcmp(argv[1], "--set-boot3")) {
			int three = !strcmp(argv[1], "--set-boot3");
			mach_port_t t[3] = { bootstrap_port, three ? bootstrap_port : MACH_PORT_NULL, three ? bootstrap_port : MACH_PORT_NULL };
			own = bootstrap_port;
			if (mach_ports_register(mach_task_self(), t, 3)) return 2;
		} else if (mach_ports_register(mach_task_self(), NULL, 0)) return 2;
		if (own != MACH_PORT_NULL) { // a set for the child to inherit (an exec would drop it)
			pid_t pid; int st = 0;
			if (posix_spawn(&pid, argv[2], NULL, NULL, argv + 2, environ) || waitpid(pid, &st, 0) < 0) return 2;
			return WIFEXITED(st) ? WEXITSTATUS(st) : 2;
		}
		if (nx) { // the whole environment, then the duplicate entries
			int ne = 0; while (environ[ne]) ne++;
			char **env = calloc((size_t)ne + (size_t)nx + 1, sizeof *env);
			if (!env) return 2;
			memcpy(env, environ, (size_t)ne * sizeof *env); memcpy(env + ne, extra, (size_t)nx * sizeof *env);
			execve(argv[a], argv + a, env);
			return 2;
		}
		execv(argv[a], argv + a);
		return 2;
	}
	mach_port_t p = MACH_PORT_NULL;
	mach_port_array_t a = 0; mach_msg_type_number_t n = 0;
	int host = bootstrap_look_up(bootstrap_port, "com.apple.system.notification_center", &p) == KERN_SUCCESS;
	if (!mach_ports_lookup(mach_task_self(), &a, &n)) {
		for (mach_msg_type_number_t i = 0; i < n; i++) if (MACH_PORT_VALID(a[i]) && bootstrap_look_up(a[i], "com.apple.system.notification_center", &p) == KERN_SUCCESS) host = 1;
		dh_regport_release(a, n);
	}
	printf("regs=%d host=%d\n", dh_regport_count(), host);
	return 0;
}
