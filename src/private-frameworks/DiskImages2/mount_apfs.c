// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include <DiskArbitration/DiskArbitrationPrivate.h>
#include <darling-dmg/darling_dmg.h>
#include <errno.h>
#include <grp.h>
#include <limits.h>
#include <pwd.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int readID(const char *text, uint32_t *id, bool group)
{
	char *end;
	errno = 0;
	unsigned long long value = strtoull(text, &end, 10);
	if (end != text && *end == '\0') {
		if (errno != 0 || value >= UINT32_MAX)
			return EINVAL;
		*id = (uint32_t) value;
		return 0;
	}

	if (group) {
		struct group *entry = getgrnam(text);
		if (!entry)
			return EINVAL;
		*id = entry->gr_gid;
	} else {
		struct passwd *entry = getpwnam(text);
		if (!entry)
			return EINVAL;
		*id = entry->pw_uid;
	}
	return 0;
}

static int readOptions(const char *options, uint32_t *flags)
{
	char *buffer = strdup(options);
	if (!buffer)
		return ENOMEM;
	int error = 0;
	char *cursor;
	for (char *option = strtok_r(buffer, ",", &cursor); option; option = strtok_r(NULL, ",", &cursor)) {
		if (strcmp(option, "rdonly") == 0 || strcmp(option, "ro") == 0)
			continue;
		if (strcmp(option, "nodev") == 0)
			*flags |= DARLING_DMG_MOUNT_NODEV;
		else if (strcmp(option, "nosuid") == 0)
			*flags |= DARLING_DMG_MOUNT_NOSUID;
		else if (strcmp(option, "noatime") == 0)
			*flags |= DARLING_DMG_MOUNT_NOATIME;
		else if (strcmp(option, "nobrowse") == 0)
			*flags |= DARLING_DMG_MOUNT_NOBROWSE;
		else {
			fprintf(stderr, "mount_apfs: unsupported option %s\n", option);
			error = ENOTSUP;
			break;
		}
	}
	free(buffer);
	return error;
}

static void refreshMountedVolume(DASessionRef session, const char *path)
{
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), true);
	if (!url)
		return;
	DADiskRef volume = DADiskCreateFromVolumePath(NULL, session, url);
	if (volume)
		CFRelease(volume);
	CFRelease(url);
}

static int mountImage(const char *disk, const char *path, const struct darling_dmg_mount_options *mountOptions)
{
	char mountPoint[PATH_MAX];
	if (!realpath(path, mountPoint))
		return errno;

	DASessionRef session = DASessionCreate(kCFAllocatorDefault);
	if (!session)
		return EIO;
	int fd = _DADiskCopyImageDescriptor(session, disk);
	if (fd < 0) {
		int error = errno;
		CFRelease(session);
		return error;
	}

	darling_dmg_image *image;
	int error = darling_dmg_open_fd(fd, &image);
	close(fd);
	if (error) {
		CFRelease(session);
		return error;
	}

	struct darling_dmg_attachment_info info;
	error = darling_dmg_copy_attachment_info(image, &fd, &info);
	if (!error) {
		close(fd);
		if (strcmp(info.volume_kind, "apfs") != 0)
			error = EFTYPE;
	}
	if (!error) {
		struct darling_dmg_attach_options options = { .mount_point = mountPoint };
		struct darling_dmg_mount_options namedOptions = *mountOptions;
		char devicePath[64];
		const char *name = strncmp(disk, "/dev/", 5) == 0 ? disk + 5 : disk;
		snprintf(devicePath, sizeof(devicePath), "/dev/%s", name);
		namedOptions.source_name = devicePath;
		char actual[PATH_MAX];
		error = darling_dmg_attach_with_mount_options(image, &options, &namedOptions, actual, sizeof(actual));
		if (!error && strcmp(actual, mountPoint) != 0)
			error = EBUSY;
		if (!error)
			refreshMountedVolume(session, mountPoint);
	}
	if (error) {
		const char *message = darling_dmg_attach_messages(image);
		if (message)
			fprintf(stderr, "mount_apfs: %s\n", message);
	}
	darling_dmg_close(image);
	CFRelease(session);
	return error;
}

int main(int argc, char **argv)
{
	struct darling_dmg_mount_options options = { .uid = UINT32_MAX, .gid = UINT32_MAX };
	int option;
	int error = 0;
	while (!error && (option = getopt(argc, argv, "o:u:g:")) != -1) {
		switch (option) {
			case 'o': error = readOptions(optarg, &options.flags); break;
			case 'u': error = readID(optarg, &options.uid, false); break;
			case 'g': error = readID(optarg, &options.gid, true); break;
			default: error = EINVAL;
		}
	}
	if (error || argc - optind != 2) {
		fprintf(stderr, "usage: mount_apfs [-o options] [-u user] [-g group] device directory\n");
		return 2;
	}

	error = mountImage(argv[optind], argv[optind + 1], &options);
	if (error) {
		fprintf(stderr, "mount_apfs: %s: %s\n", argv[optind], strerror(error));
		return 1;
	}
	return 0;
}
