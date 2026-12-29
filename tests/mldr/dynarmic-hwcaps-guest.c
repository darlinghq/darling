/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdio.h>
#include <sys/sysctl.h>

int main(void)
{
	static const struct {
		const char* name;
		int value;
	} expected[] = {
		{"hw.optional.arm64", 1},
		{"hw.optional.floatingpoint", 1},
		{"hw.optional.neon", 1},
		{"hw.optional.armv8_crc32", 1},
		{"hw.optional.armv8_1_atomics", 1},
		{"hw.optional.arm.FEAT_CRC32", 1},
		{"hw.optional.arm.FEAT_LSE", 1},
		{"hw.optional.arm.FEAT_AES", 1},
		{"hw.optional.arm.FEAT_PMULL", 1},
		{"hw.optional.arm.FEAT_SHA1", 1},
		{"hw.optional.arm.FEAT_SHA256", 1},
		{"hw.optional.arm.FEAT_FP16", 0},
		{"hw.optional.arm.FEAT_RDM", 0},
		{"hw.optional.arm.FEAT_FRINTTS", 0},
		{"hw.optional.arm.FEAT_SSBS", 0},
	};
	int failures = 0;
	for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
		int value = -1;
		size_t size = sizeof(value);
		if (sysctlbyname(expected[i].name, &value, &size, NULL, 0) != 0 ||
				size != sizeof(value) || value != expected[i].value) {
			fprintf(stderr, "%s returned %d (expected %d)\n",
				expected[i].name, value, expected[i].value);
			++failures;
		}
	}
	return failures != 0;
}
