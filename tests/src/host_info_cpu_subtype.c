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
 * The CPU type and subtype of the host on x86: host_info(HOST_BASIC_INFO),
 * host_info(HOST_PREFERRED_USER_ARCH), processor_info(PROCESSOR_BASIC_INFO)
 * and the hw.cputype/hw.cpusubtype sysctls all give CPU_TYPE_X86 (no 64-bit
 * ABI bit, for 32-bit and 64-bit processes alike) and, on a CPU with the
 * "Haswell feature subset" (FMA, SSE4.2, MOVBE, POPCNT, AVX, LZCNT, BMI1,
 * AVX2, BMI2), CPU_SUBTYPE_X86_64_H; otherwise CPU_SUBTYPE_X86_ARCH1, as the
 * open-source XNU decides it. NXGetLocalArchInfo() then names "x86_64h".
 * Observed on Mac OS X 10.14.4 (x86_64 and i386 processes): type 7,
 * subtype 8, "x86_64h", in every one of these places.
 *
 * Prints PASS and exits 0.
 */
#include <cpuid.h>
#include <mach-o/arch.h>
#include <mach/mach.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>

static int failures;

static void check(const char *what, long got, long expected)
{
	if (got != expected) {
		printf("FAIL: %s: got %ld, expected %ld\n", what, got, expected);
		failures++;
	}
}

static int haswell_subset(void)
{
	unsigned int a, b, c, d;

	if (__get_cpuid_max(0, NULL) < 7 || __get_cpuid_max(0x80000000, NULL) < 0x80000001)
		return 0;
	__cpuid(1, a, b, c, d);
	if (!(c & (1u << 12)) || !(c & (1u << 20)) || !(c & (1u << 22)) || !(c & (1u << 23)) || !(c & (1u << 28)))
		return 0;
	__cpuid(0x80000001, a, b, c, d);
	if (!(c & (1u << 5)))
		return 0;
	__cpuid_count(7, 0, a, b, c, d);
	return (b & (1u << 3)) && (b & (1u << 5)) && (b & (1u << 8));
}

static int sysctl_int(const char *name)
{
	int value = -1;
	size_t length = sizeof(value);

	if (sysctlbyname(name, &value, &length, NULL, 0) != 0) {
		printf("FAIL: sysctl %s failed\n", name);
		failures++;
	}
	return value;
}

int main(void)
{
	cpu_subtype_t expected = haswell_subset() ? CPU_SUBTYPE_X86_64_H : CPU_SUBTYPE_X86_ARCH1;
	host_basic_info_data_t basic;
	host_preferred_user_arch_data_t preferred;
	processor_basic_info_data_t processor;
	processor_port_array_t processors;
	mach_msg_type_number_t count, processor_count;
	host_t host;
	kern_return_t kr;
	const NXArchInfo *local;

	count = HOST_BASIC_INFO_COUNT;
	kr = host_info(mach_host_self(), HOST_BASIC_INFO, (host_info_t)&basic, &count);
	check("HOST_BASIC_INFO result", kr, KERN_SUCCESS);
	check("HOST_BASIC_INFO cpu_type", basic.cpu_type, CPU_TYPE_X86);
	check("HOST_BASIC_INFO cpu_subtype", basic.cpu_subtype, expected);

	count = HOST_PREFERRED_USER_ARCH_COUNT;
	kr = host_info(mach_host_self(), HOST_PREFERRED_USER_ARCH, (host_info_t)&preferred, &count);
	check("HOST_PREFERRED_USER_ARCH result", kr, KERN_SUCCESS);
	check("HOST_PREFERRED_USER_ARCH cpu_type", preferred.cpu_type, CPU_TYPE_X86);
	check("HOST_PREFERRED_USER_ARCH cpu_subtype", preferred.cpu_subtype, expected);

	kr = host_processors(mach_host_self(), &processors, &processor_count);
	if (kr == KERN_SUCCESS && processor_count > 0) {
		count = PROCESSOR_BASIC_INFO_COUNT;
		kr = processor_info(processors[0], PROCESSOR_BASIC_INFO, &host, (processor_info_t)&processor, &count);
		check("PROCESSOR_BASIC_INFO result", kr, KERN_SUCCESS);
		check("PROCESSOR_BASIC_INFO cpu_type", processor.cpu_type, CPU_TYPE_X86);
		check("PROCESSOR_BASIC_INFO cpu_subtype", processor.cpu_subtype, expected);
	}
	/* host_processors() needs the privileged host port; an ordinary process may not have it */

	check("hw.cputype", sysctl_int("hw.cputype"), CPU_TYPE_X86);
	check("hw.cpusubtype", sysctl_int("hw.cpusubtype"), expected);

	if (expected == CPU_SUBTYPE_X86_64_H) {
		local = NXGetLocalArchInfo();
		if (local == NULL || strcmp(local->name, "x86_64h") != 0) {
			printf("FAIL: NXGetLocalArchInfo: got %s, expected x86_64h\n", local ? local->name : "NULL");
			failures++;
		}
	}

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
