/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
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

#ifndef _DARPATH_MAP_H
#define _DARPATH_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// The prefix's /Volumes/<name> links: a host directory the guest reaches under a name of its own,
// the way Wine gives a drive letter to a directory. darpath knows both spellings of every path, so it
// is also the tool that makes and removes these.
//
// A mapping is a symbolic link at <prefix>/Volumes/<name> whose target is the guest spelling of the
// host directory: <systemRoot>/<host path>, that is "/Volumes/SystemRoot/..." — the one path the
// guest's vchroot resolves in the host's own root (see the launcher's host link rules and
// src/external/xnu/darling/.../linux_premigration/vchroot_userspace.c, EXIT_PATH). The prefix is the
// upper layer of the container's overlay, so a mapping made while a container runs is visible in it
// at once and nothing has to be mounted; a mapping made while none runs is there when one starts.
//
// Only mappings of this shape are ever touched: a directory or file of the image that happens to
// live in the prefix's /Volumes (SystemRoot itself, DarlingEmulatedDrive) is not a mapping and is
// never replaced or removed.
//
// systemRoot is the guest spelling of the host's root ("/Volumes/SystemRoot", SYSTEM_ROOT in
// darling-config.h). It is a parameter so that this file stays testable without a Darling build
// (tests/darpath/map.c passes the same string the build passes).

enum darpath_map_error
{
	DARPATH_MAP_OK = 0,
	// <prefix>/Volumes is not a directory: the prefix does not exist yet.
	DARPATH_MAP_PREFIX_MISSING,
	// Empty, ".", "..", or more than one path component.
	DARPATH_MAP_NAME_INVALID,
	// A name the system image owns: SystemRoot, DarlingEmulatedDrive.
	DARPATH_MAP_NAME_RESERVED,
	// Not absolute, or the host's root itself.
	DARPATH_MAP_TARGET_INVALID,
	// A system directory: /dev, /proc, /sys, /etc, /boot, /run, /root.
	DARPATH_MAP_TARGET_RESERVED,
	// Something is already there; replacing it takes --force (and a mapping).
	DARPATH_MAP_EXISTS,
	// Not there, or not one of these links, so it is not ours to remove.
	DARPATH_MAP_NOT_A_MAPPING,
	DARPATH_MAP_TOO_LONG,
	DARPATH_MAP_IO,
};

// A message for the user, without a trailing period. Never NULL.
const char* darpathMapErrorMessage(enum darpath_map_error error);

// Whether `name` may be used for a mapping. Sets *error (when not NULL) to the reason when it may
// not.
bool darpathMapNameAllowed(const char* name, enum darpath_map_error* error);

// Whether the guest may be given this host path as a mapping of its own. The system directories are
// refused: the guest already reaches the host's root through systemRoot, and a mapping that let a
// program write the host's /dev, /proc, /sys or /etc would take it out of its prefix. Everything
// else — a game library under /media or /home, a shared font directory, /tmp — is allowed.
bool darpathMapTargetAllowed(const char* hostPath);

// Creates <prefix>/Volumes/name -> <systemRoot><hostPath>. hostPath must be absolute and allowed.
// force replaces an existing mapping (never anything else).
enum darpath_map_error darpathMapAdd(const char* prefix, const char* systemRoot, const char* name,
	const char* hostPath, bool force);

// Removes the mapping `name`. Anything that is not a mapping of this shape stays.
enum darpath_map_error darpathMapRemove(const char* prefix, const char* systemRoot, const char* name);

// Lists the mappings of `prefix`: with json, one JSON array of objects with the keys name, host_path
// and target; without it, one "name -> host path" line each. Nothing else in /Volumes is listed.
enum darpath_map_error darpathMapList(FILE* out, const char* prefix, const char* systemRoot, bool json);

// The guest spelling of `hostPath` when a mapping covers it (the longest name wins), into out;
// false when no mapping does. For a launcher that would rather hand the guest the name it chose.
bool darpathMapHostToGuest(const char* prefix, const char* systemRoot, const char* hostPath, char* out, size_t size);

// The host path a guest path under /Volumes/<name> names, into out; false when that is not a mapping.
bool darpathMapGuestToHost(const char* prefix, const char* systemRoot, const char* guestPath, char* out, size_t size);

#endif
