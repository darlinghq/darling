// Copyright (C) 2026 Lubos Dolezel
// kern.num_taskthreads, kern.wq_max_threads, kern.wq_max_constrained_threads:
// by name and by MIB, size query, short buffer
#include <errno.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/sysctl.h>

static int check(const char* name, int expected)
{
	int value = 0, fail = 0, mib[CTL_MAXNAME];
	size_t size = sizeof(value), n = CTL_MAXNAME;
	char small;

	if (sysctlbyname(name, &value, &size, NULL, 0) != 0 || size != sizeof(int) || value != expected)
		fail++, printf("FAIL %s by name: %d errno %d\n", name, value, errno);
	if (sysctlnametomib(name, mib, &n) != 0 || n != 2 || mib[0] != CTL_KERN)
	{
		printf("FAIL %s nametomib n=%zu\n", name, n);
		return fail + 1;
	}
	value = 0;
	size = sizeof(value);
	if (sysctl(mib, n, &value, &size, NULL, 0) != 0 || value != expected)
		fail++, printf("FAIL %s by MIB: %d\n", name, value);
	size = 0;
	if (sysctl(mib, n, NULL, &size, NULL, 0) != 0 || size != sizeof(int))
		fail++, printf("FAIL %s size query %zu\n", name, size);
	size = 1;
	if (sysctl(mib, n, &small, &size, NULL, 0) != -1 || errno != ENOMEM)
		fail++, printf("FAIL %s short buffer errno %d\n", name, errno);
	printf("%s %d\n", name, value);
	return fail;
}

int main(void)
{
	int fail = check("kern.num_taskthreads", 2048)
		+ check("kern.wq_max_threads", 512)
		+ check("kern.wq_max_constrained_threads", 64);
	puts(fail ? "FAILED" : "all checks passed");
	return fail != 0;
}
