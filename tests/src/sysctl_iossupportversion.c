/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * kern.iossupportversion is the iOSSupportVersion of the system (major.minor, as macOS 26.7.3 answers "26.7"); a
 * macOS without iOS support has no such sysctl (ENOENT on macOS 10.14.4). Prints PASS and exits 0.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>

int main(void)
{
	char release[32], support[32];
	size_t len = sizeof(release);
	int major = 0, minor = 0;

	if (sysctlbyname("kern.osproductversion", release, &len, NULL, 0) != 0 || sscanf(release, "%d.%d", &major, &minor) < 1)
	{
		printf("FAIL: kern.osproductversion\n");
		return 1;
	}

	len = sizeof(support);
	int ret = sysctlbyname("kern.iossupportversion", support, &len, NULL, 0);
	if (major == 10 && minor < 15)
	{
		if (ret != -1 || errno != ENOENT)
		{
			printf("FAIL: %s has kern.iossupportversion (%d, %s)\n", release, ret, strerror(errno));
			return 1;
		}
		printf("PASS\n");
		return 0;
	}

	char want[32];
	snprintf(want, sizeof(want), "%d.%d", major, minor);
	if (ret != 0 || strcmp(support, want) != 0 || len != strlen(want) + 1)
	{
		printf("FAIL: %d %s len %zu, want %s\n", ret, ret ? strerror(errno) : support, len, want);
		return 1;
	}

	// the same by MIB
	int mib[CTL_MAXNAME];
	size_t miblen = CTL_MAXNAME;
	len = sizeof(support);
	if (sysctlnametomib("kern.iossupportversion", mib, &miblen) != 0 || sysctl(mib, miblen, support, &len, NULL, 0) != 0
		|| strcmp(support, want) != 0)
	{
		printf("FAIL: by MIB: %s\n", strerror(errno));
		return 1;
	}
	printf("PASS %s\n", support);
	return 0;
}
