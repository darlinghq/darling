/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef LAUNCHER_TIMEZONE_H
#define LAUNCHER_TIMEZONE_H

#include <stdbool.h>
#include <stddef.h>

// The name of the time zone a localtime link (the host's /etc/localtime) stands for, such as
// "Europe/Prague": what follows the zoneinfo directory in the first link target that has one. Links are
// followed one by one, because zone files can be links to each other and the last one may have another
// name. False if the path is no link, or leads nowhere near a zoneinfo directory, or if zoneDirectory
// (where the guest finds the zone files) has no file of that name.
bool launcherTimeZoneName(const char* localtimePath, const char* zoneDirectory, char* name, size_t size);

// Points a prefix's localtime link at what macOS has there, LAUNCHER_ZONEINFO_DIR/<zone>, or at the host's own
// file (LAUNCHER_HOST_LOCALTIME) if zone is NULL. Only a missing link, the install layout's link
// (LAUNCHER_HOST_LOCALTIME) and the link written here last are replaced. Anything else is a time zone set in
// the prefix, and stays. record is the path of a link with the target that was written last.
// Returns 0, or -1 with errno set.
int launcherSetLocaltimeLink(const char* path, const char* record, const char* zone);

#define LAUNCHER_ZONEINFO_DIR "/var/db/timezone/zoneinfo"
#define LAUNCHER_HOST_LOCALTIME "/Volumes/SystemRoot/etc/localtime"

#endif
