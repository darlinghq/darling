// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The operating system calls for devices, volumes and file systems. A volume is a folder of the host, so its device has no blocks that
// could be read, and it cannot be formatted.

#include "iigs_os_internal.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

#define MAX_BLOCKS 65535u /* of a ProDOS volume */

static uint32_t blocks(uint64_t count, uint64_t size)
{
	return size && count > (uint64_t)MAX_BLOCKS * OS_BLOCK / size ? MAX_BLOCKS : (uint32_t)(count * size / OS_BLOCK);
}

static uint16_t capacity(const struct os_volume *volume, uint32_t *total, uint32_t *available)
{
	struct statvfs stats;
	if (fstatvfs(volume->fd, &stats) < 0)
		return os_errno(errno);
	*total = blocks(stats.f_blocks, stats.f_frsize);
	*available = volume->read_only ? 0 : blocks(stats.f_bavail, stats.f_frsize);
	return 0;
}

/* The device by its name, or by that of its volume where the call takes it */
static uint16_t named_device(const struct os_call *call, unsigned *number)
{
	char name[OS_PATH];
	uint16_t error = os_string(call, os_arg(call, 1), name);
	if (error)
		return error;
	*number = os_find_device(call->os, name);
	if (*number)
		return 0;
	char *volume = name + 1;
	size_t length = strlen(name);
	if (call->operation != 0x20 || (name[0] != ':' && name[0] != '/'))
		return OS_NO_DEVICE;
	if (length > 2 && name[length - 1] == name[0])
		name[length - 1] = 0;
	if (!*volume || strpbrk(volume, ":/"))
		return OS_SYNTAX;
	*number = os_find_volume(call->os, volume);
	return *number ? 0 : OS_VOLUME;
}

static uint16_t volume_info(struct os_call *call, const struct os_volume *volume)
{
	char name[sizeof(volume->name) + 1];
	uint32_t total, available;
	(void)snprintf(name, sizeof(name), "%c%s", call->standard ? ':' : '/', volume->name);
	uint16_t error = os_result_string(call, os_arg(call, 2), name);
	if (!error)
		error = capacity(volume, &total, &available);
	if (error)
		return error;
	os_put(call, 3, total);
	os_put(call, 4, available);
	os_put(call, 5, OS_PRODOS);
	os_put(call, 6, OS_BLOCK);
	return 0;
}

static uint16_t device_info(struct os_call *call, const struct os_volume *volume)
{
	uint32_t total, available;
	uint16_t error = os_result_string(call, os_arg(call, 2), volume->device);
	if (!error)
		error = capacity(volume, &total, &available);
	if (error)
		return error;
	/* A block device that can be read, and written if the volume can; a hard disk of no particular kind; the driver's version 1.00;
	 * no slot, no unit and no links to other devices */
	os_put(call, 3, 0x00a0u | (volume->read_only ? 0u : 0x40u));
	os_put(call, 4, total);
	os_put(call, 5, 0);
	os_put(call, 6, 0);
	os_put(call, 7, 0x1000);
	os_put(call, 8, 0x0013);
	os_put(call, 9, 0);
	os_put(call, 10, 0);
	/* The manual does not say what the extended information is. */
	return os_pointer(os_arg(call, 11)) ? OS_UNAVAILABLE : 0;
}

static uint16_t status(struct os_call *call, const struct os_volume *volume)
{
	uint32_t code = os_arg(call, 2), count = os_arg(call, 4), size = 2, total, available;
	uint8_t list[6] = {0};
	os_put(call, 5, 0);
	switch (code) {
	case 0: {
		if (count >= sizeof(list))
			size = sizeof(list);
		uint16_t error = capacity(volume, &total, &available);
		if (error)
			return error;
		/* A disk is in the drive, and perhaps write-protected. */
		iigs_write(list, 2, 0x10u | (volume->read_only ? 4u : 0u));
		iigs_write(list + 2, 4, total);
		break;
	}
	case 1: /* no configuration parameters: the length of the list is 0 */
	case 2: /* A block device always waits. */
		break;
	case 3: /* no formatting options */
		return 0;
	default:
		return OS_CODE;
	}
	if (count < size || !iigs_guest_write(call->inv->memory, os_pointer(os_arg(call, 3)), list, size))
		return OS_BAD_CALL;
	os_put(call, 5, size);
	return 0;
}

static uint16_t control(struct os_call *call)
{
	uint32_t code = os_arg(call, 2);
	uint8_t word[2];
	os_put(call, 5, 0);
	switch (code) {
	case 0: /* ResetDevice: there is nothing to reset. */
	case 6: /* AssignPartitionOwner does nothing on a device without partitions. */
		return 0;
	case 3: /* SetConfigParameters: the list must be as long as that of DStatus, which is empty. */
	case 4: /* SetWaitStatus: a block device can only be told to wait. */
		if (os_arg(call, 4) != 2 || !iigs_guest_read(call->inv->memory, os_pointer(os_arg(call, 3)), word, 2))
			return OS_BAD_CALL;
		/* The manual has both $53 and $22 for a device that shall not wait; $53 is what it tells the writer of a driver. */
		if (iigs_read(word, 2))
			return code == 3 ? OS_BAD_CALL : OS_PARAM;
		os_put(call, 5, 2);
		return 0;
	default: /* No folder can be formatted or ejected, or signal anything. */
		return OS_CODE;
	}
}

static uint16_t rename_device(const struct os_call *call, struct os_volume *volume)
{
	char name[OS_PATH];
	uint16_t error = os_string(call, os_arg(call, 2), name);
	if (error)
		return error;
	size_t length = strlen(name);
	if (!length || length > 31 || strpbrk(name, ":/"))
		return OS_PARAM;
	for (size_t i = 0; i < length; ++i) {
		if (name[i] <= ' ' || name[i] >= 0x7f || (name[i] >= 'a' && name[i] <= 'z'))
			return OS_PARAM;
	}
	if (os_find_device(call->os, name))
		return OS_DEVICE_NAME;
	strcpy(volume->device, name);
	return 0;
}

static uint16_t file_system_info(struct os_call *call)
{
	if (os_arg(call, 1) != 1)
		return OS_PARAM;
	os_put(call, 2, OS_PRODOS);
	os_put(call, 4, 0x0100);
	os_put(call, 5, 0);
	os_put(call, 6, OS_BLOCK);
	os_put(call, 7, MAX_BLOCKS);
	os_put(call, 8, OS_MAX_FILE);
	return call->count >= 3 ? os_result_string(call, os_arg(call, 3), "ProDOS") : 0;
}

/* GS/OS Reference, chapter 12, FSTSpecific */
static uint16_t file_system_call(struct os_call *call)
{
	struct iigs_os *os = call->os;
	uint32_t value = os_arg(call, 3);
	if (os_arg(call, 1) != OS_PRODOS)
		return OS_FST;
	if (call->count != 3)
		return OS_COUNT;
	switch (os_arg(call, 2)) {
	case 0x0001:
		if (value > OS_STAMP_ALL)
			return OS_PARAM;
		os->stamp = value;
		return 0;
	case 0x8001:
		os_put(call, 3, os->stamp);
		return 0;
	case 0x0002:
		if (value > 1)
			return OS_PARAM;
		os->uppercase = !value;
		return 0;
	case 0x8002:
		os_put(call, 3, !os->uppercase);
		return 0;
	default:
		return OS_PARAM;
	}
}

uint16_t os_device(struct os_call *call)
{
	struct iigs_os *os = call->os;
	unsigned number = os_arg(call, 1);
	switch (call->operation) {
	case 0x21:
		/* ProDOS 16 Reference, GET_LAST_DEV: the error before the first access to any */
		if (!os->last_device)
			return OS_UNAVAILABLE;
		os_put(call, 1, os->last_device);
		return 0;
	case 0x2b: return file_system_info(call);
	case 0x33: return file_system_call(call);
	/* No device can interrupt a program: there is no place for a handler, and none that could be removed. */
	case 0x31: return OS_IRQ_FULL;
	case 0x32: return OS_PARAM;
	case 0x08: case 0x20: case 0x24: case 0x25: {
		uint16_t error = named_device(call, &number);
		if (error)
			return error;
		break;
	}
	}
	if (!number || number > os->volume_count)
		return OS_DEVICE;
	struct os_volume *volume = &os->volumes[number - 1];
	os->last_device = (uint16_t)number;
	switch (call->operation) {
	case 0x08: return volume_info(call, volume);
	case 0x20: os_put(call, 2, number); return 0;
	case 0x22: case 0x23: return OS_DISCONNECTED;
	case 0x24: case 0x25: return OS_UNSUPPORTED;
	case 0x2c: return device_info(call, volume);
	case 0x2d: return status(call, volume);
	case 0x2e: return control(call);
	case 0x36: return rename_device(call, volume);
	default: /* DRead and DWrite */
		os_put(call, 6, 0);
		return OS_REQUEST;
	}
}
