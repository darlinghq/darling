// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <errno.h>
#include <stdio.h>

#define EXPORT __attribute__((visibility("default")))

// Darling has no volumes of these kinds. macOS gave this error on an Intel Mac, why is not known. Neither are the arguments.
EXPORT int abm_get_isc_device_path(void)
{
	fprintf(stderr, "apfs_boot_mount: abm_get_isc_device_path is a stub\n");
	return ENOTSUP;
}

EXPORT int abm_get_recovery_device_path(void)
{
	fprintf(stderr, "apfs_boot_mount: abm_get_recovery_device_path is a stub\n");
	return ENOTSUP;
}
