// Copyright (C) 2026 Lubos Dolezel
//
// Calls that need privilege reach the host and answer as it does, not with ENOSYS. None of them can change anything:
// the directory does not exist and the names are too long.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <sys/types.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (%s)\n", __LINE__, #cond, strerror(errno)); g_failures++; } } while (0)

int main(void)
{
	static char name[1024];
	int domain[2] = { CTL_KERN, KERN_NISDOMAINNAME };

	CHECK(chroot("/no/such/directory") == -1);
	CHECK(errno == ENOENT);

	// EPERM without the privilege, EINVAL or ENAMETOOLONG with it
	memset(name, 'n', sizeof(name) - 1);
	CHECK(sethostname(name, sizeof(name) - 1) == -1);
	CHECK(errno == EPERM || errno == EINVAL || errno == ENAMETOOLONG);
	CHECK(sysctl(domain, 2, NULL, NULL, name, sizeof(name) - 1) == -1);
	CHECK(errno == EPERM || errno == EINVAL || errno == ENAMETOOLONG);

	printf(g_failures ? "FAILED: %d\n" : "PASS host_names\n", g_failures);
	return g_failures != 0;
}
