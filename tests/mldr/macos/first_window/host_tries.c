// SPDX-License-Identifier: GPL-3.0-only
// A host program that runs in the place of dmac under guest.sb and tries what needs the Mac's own libraries. Argument: a name of shared
// memory and of a semaphore that were made outside;
// with make or remove after it, it is the one outside. One line per try, as in escape.c.
#include <IOKit/IOKitLib.h>
#include <fcntl.h>
#include <semaphore.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

static void say(const char *what, int reached) { printf("%s: %s\n", what, reached ? "REACHED" : "refused"); }

int main(int argc, char **argv)
{
	mach_port_t p = 0;
	io_connect_t c = 0;
	if (argc == 3 && !strcmp(argv[2], "make")) return shm_open(argv[1], O_CREAT | O_RDWR, 0600) < 0 || sem_open(argv[1], O_CREAT, 0600, 0) == SEM_FAILED;
	if (argc == 3 && !strcmp(argv[2], "remove")) return !!shm_unlink(argv[1]) + !!sem_unlink(argv[1]);
	if (argc != 2) return 2;
	say("Mach service", bootstrap_look_up(bootstrap_port, "com.apple.system.notification_center", &p) == 0);
	io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOSurfaceRoot"));
	say("device driver", s && IOServiceOpen(s, mach_task_self(), 0, &c) == 0);
	say("shared memory", shm_open(argv[1], O_RDWR) >= 0);
	say("semaphore", sem_open(argv[1], 0) != SEM_FAILED);
	return 0;
}
