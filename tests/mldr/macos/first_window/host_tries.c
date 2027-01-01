// SPDX-License-Identifier: GPL-3.0-only
// A host program that runs in the place of dmac under guest.sb and tries what needs the Mac's own libraries. Argument: a name of shared
// memory (its hash is the key of a SysV one) and of a semaphore that were made outside;
// with make or remove after it, it is the one outside. One line per try, as in escape.c.
#include <IOKit/IOKitLib.h>
#include <fcntl.h>
#include <libproc.h>
#include <semaphore.h>
#include <spawn.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static key_t key(const char *s) { unsigned k = 5381; while (*s) k = k * 33 + (unsigned char)*s++; return (key_t)(k & 0x7fffffff) | 1; }
static void say(const char *what, int reached) { printf("%s: %s\n", what, reached ? "REACHED" : "refused"); }

int main(int argc, char **argv)
{
	mach_port_t p = 0;
	io_connect_t c = 0;
	if (argc == 3 && !strcmp(argv[2], "child")) return getsid(0) == getpid() ? 7 : 0;
	if (argc == 3 && !strcmp(argv[2], "make")) return shmget(key(argv[1]), 4096, IPC_CREAT | 0600) < 0 || shm_open(argv[1], O_CREAT | O_RDWR, 0600) < 0 || sem_open(argv[1], O_CREAT, 0600, 0) == SEM_FAILED;
	if (argc == 3 && !strcmp(argv[2], "remove")) return !!shmctl(shmget(key(argv[1]), 0, 0), IPC_RMID, NULL) + !!shm_unlink(argv[1]) + !!sem_unlink(argv[1]);
	if (argc != 2) return 2;
	say("Mach service", bootstrap_look_up(bootstrap_port, "com.apple.system.notification_center", &p) == 0);
	io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOSurfaceRoot"));
	say("device driver", s && IOServiceOpen(s, mach_task_self(), 0, &c) == 0);
	say("shared memory", shm_open(argv[1], O_RDWR) >= 0);
	say("SysV memory", shmget(key(argv[1]), 0, 0) >= 0);
	posix_spawnattr_t a; // a child in a session of its own would be out of the script's sight
	pid_t kid = 0;
	int st = 0;
	char *av[] = { argv[0], argv[1], "child", NULL };
	posix_spawnattr_init(&a);
	posix_spawnattr_setflags(&a, POSIX_SPAWN_SETSID);
	say("a child's own session", !posix_spawn(&kid, argv[0], NULL, &a, av, environ) && waitpid(kid, &st, 0) == kid && WIFEXITED(st) && WEXITSTATUS(st) == 7);
	say("semaphore", sem_open(argv[1], 0) != SEM_FAILED);
	static char buf[1 << 20]; // the process asked about is the test itself, which started this one; the content is not printed
	size_t len = sizeof buf;
	int mib[] = { CTL_KERN, KERN_PROCARGS2, getppid() };
	say("path of another process", proc_pidpath(getppid(), buf, PROC_PIDPATHINFO_MAXSIZE) > 0);
	say("arguments of another process", sysctl(mib, 3, buf, &len, NULL, 0) == 0);
	return 0;
}
