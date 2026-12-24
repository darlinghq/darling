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
 * The commpage's cache line size field (_COMM_PAGE_CACHE_LINESIZE in XNU's
 * public cpu_capabilities.h) holds the same non-zero power of two as the
 * hw.cachelinesize sysctl.
 *
 * Prints PASS and exits 0.
 */
#define PRIVATE 1
#include <machine/cpu_capabilities.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/sysctl.h>

int main(void)
{
	uint16_t commpage_size = *(volatile uint16_t *)(uintptr_t)_COMM_PAGE_CACHE_LINESIZE;
	int64_t sysctl_size = 0;
	size_t length = sizeof(sysctl_size);

	if (sysctlbyname("hw.cachelinesize", &sysctl_size, &length, NULL, 0) != 0) {
		perror("FAIL: sysctlbyname(hw.cachelinesize)");
		return 1;
	}
	if (commpage_size == 0 || (commpage_size & (commpage_size - 1)) != 0) {
		printf("FAIL: commpage cache line size is %u\n", commpage_size);
		return 1;
	}
	if (commpage_size != sysctl_size) {
		printf("FAIL: commpage says %u, hw.cachelinesize says %lld\n", commpage_size, (long long)sysctl_size);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
