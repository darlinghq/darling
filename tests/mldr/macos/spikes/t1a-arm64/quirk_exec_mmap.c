/* SPDX-License-Identifier: GPL-3.0-only */
/* Pins the QUIRK in launcher.c: PROT_EXEC file mmap fails with EPERM, map-then-mprotect succeeds. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	int fd = open(argv[1], O_RDONLY);
	if (fd < 0) return 2;
	void *direct = mmap(0, 0x4000, PROT_READ | PROT_EXEC, MAP_PRIVATE, fd, 0);
	int direct_errno = errno;
	void *ro = mmap(0, 0x4000, PROT_READ, MAP_PRIVATE, fd, 0);
	int ok = direct == MAP_FAILED && direct_errno == EPERM && ro != MAP_FAILED && mprotect(ro, 0x4000, PROT_READ | PROT_EXEC) == 0;
	puts(ok ? "quirk_exec_mmap: holds" : "quirk_exec_mmap: DOES NOT HOLD");
	return ok ? 0 : 1;
}
