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
 * The CPU counts in the commpage (XNU's public cpu_capabilities.h) are those
 * the sysctls report: _COMM_PAGE_NCPUS and the count inside the capabilities
 * hw.ncpu, _COMM_PAGE_ACTIVE_CPUS hw.activecpu, _COMM_PAGE_LOGICAL_CPUS
 * hw.logicalcpu_max. libdispatch takes the width of dispatch_apply() from here.
 *
 * Prints PASS and exits 0.
 */
#define PRIVATE 1
#include <machine/cpu_capabilities.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/sysctl.h>

static int failures;

static void check(const char* field, unsigned value, const char* name)
{
	int count = 0;
	size_t length = sizeof(count);

	if (sysctlbyname(name, &count, &length, NULL, 0) != 0) {
		printf("FAIL: sysctlbyname(%s)\n", name);
		failures++;
		return;
	}
	/* a byte in the commpage */
	if (count > 255)
		count = 255;
	if (value != (unsigned)count) {
		printf("FAIL: %s says %u, %s says %d\n", field, value, name, count);
		failures++;
	}
}

int main(void)
{
	uint32_t caps = *(volatile uint32_t *)(uintptr_t)_COMM_PAGE_CPU_CAPABILITIES;

	check("_COMM_PAGE_NCPUS", *(volatile uint8_t *)(uintptr_t)_COMM_PAGE_NCPUS, "hw.ncpu");
	check("kNumCPUs", (caps & kNumCPUs) >> kNumCPUsShift, "hw.ncpu");
	check("_COMM_PAGE_ACTIVE_CPUS", *(volatile uint8_t *)(uintptr_t)_COMM_PAGE_ACTIVE_CPUS, "hw.activecpu");
	check("_COMM_PAGE_LOGICAL_CPUS", *(volatile uint8_t *)(uintptr_t)_COMM_PAGE_LOGICAL_CPUS, "hw.logicalcpu_max");
	if (failures != 0)
		return 1;
	printf("PASS\n");
	return 0;
}
