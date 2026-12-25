// Copyright (C) 2026 Lubos Dolezel
// net.inet.udp.maxdgram: by name and by OID, size query, short buffer, read-only
#include <errno.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/sysctl.h>

int main(void)
{
	int fail = 0, value = 0, mib[4], v2 = 0;
	size_t size = sizeof(value), n = 4;
	char small;

	if (sysctlbyname("net.inet.udp.maxdgram", &value, &size, NULL, 0) != 0 || size != sizeof(int) || value != 9216)
		fail++, printf("FAIL by name: %d errno %d\n", value, errno);
	if (sysctlnametomib("net.inet.udp.maxdgram", mib, &n) != 0 || n != 4)
		fail++, printf("FAIL nametomib n=%zu\n", n);
	size = sizeof(v2);
	if (sysctl(mib, n, &v2, &size, NULL, 0) != 0 || v2 != 9216)
		fail++, printf("FAIL by mib %d\n", v2);
	size = 0;
	if (sysctl(mib, n, NULL, &size, NULL, 0) != 0 || size != sizeof(int))
		fail++, printf("FAIL size query %zu\n", size);
	size = 1;
	if (sysctl(mib, n, &small, &size, NULL, 0) != -1 || errno != ENOMEM)
		fail++, printf("FAIL short buffer errno %d\n", errno);
	printf("mib %d.%d.%d.%d %s\n", mib[0], mib[1], mib[2], mib[3], fail ? "FAILED" : "all checks passed");
	return fail != 0;
}
