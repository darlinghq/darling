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
 * sysctl.proc_translated exists on Apple silicon only: 0 for a native process, 1 under Rosetta. On Intel (observed on
 * macOS 10.14.4 and 26.7.3) there is no such sysctl (ENOENT). Prints PASS and exits 0.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>

int main(void)
{
	int value = -1;
	size_t len = sizeof(value);
	int ret = sysctlbyname("sysctl.proc_translated", &value, &len, NULL, 0);

#if defined(__arm64__)
	if (ret != 0 || value != 0 || len != sizeof(value))
	{
		printf("FAIL: %d value %d %s\n", ret, value, ret ? strerror(errno) : "");
		return 1;
	}
#else
	if (ret != -1 || errno != ENOENT)
	{
		printf("FAIL: %d value %d %s\n", ret, value, ret ? strerror(errno) : "");
		return 1;
	}
	int mib[CTL_MAXNAME];
	size_t miblen = CTL_MAXNAME;
	if (sysctlnametomib("sysctl.proc_translated", mib, &miblen) != -1 || errno != ENOENT)
	{
		printf("FAIL: the name has a MIB\n");
		return 1;
	}
#endif
	printf("PASS\n");
	return 0;
}
