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

#ifndef _LAUNCHER_SPLITCACHE_H
#define _LAUNCHER_SPLITCACHE_H

#define LAUNCHER_SPLIT_CACHE_VAR "DYLD_SHARED_CACHE_SPLIT_DIR"

// Where a split cache is kept in a prefix (the guest path; the file is in the prefix under the same path).
// This is the directory dyld names MACOSX_MRM_DYLD_SHARED_CACHE_DIR.
#define LAUNCHER_SPLIT_CACHE_GUEST_DIR "/System/Library/dyld"

// The directory darling-dyld uses by default for its pre-rebased copy of the cache, relative to the
// prefix. dyld never creates it, and uses it only if it is owned by the user and has mode 0700.
#define LAUNCHER_SPLIT_REBASED_REL "private/var/db/dyld/split-rebased"

// The value to export as LAUNCHER_SPLIT_CACHE_VAR when a new session starts, or NULL for no change.
// `current` is getenv() of the variable: any value, an empty one included, is the user's choice and
// wins. Without one, the value is LAUNCHER_SPLIT_CACHE_GUEST_DIR if `prefix` holds an arm64e or arm64
// split cache there that darling-dyld can map: a main file with the split header, and every sub-cache
// it lists present with the uuid it names (regular files, not links). Any read failure means NULL.
const char* launcherSplitCacheDir(const char* prefix, const char* current);

// Creates LAUNCHER_SPLIT_REBASED_REL in `prefix` (and the missing directories above it, mode 0755; the umask does not apply)
// with mode 0700, as the calling user. A directory that exists is left alone, whoever owns it.
// Returns 0, or the errno of the failure.
int launcherSplitRebasedEnsure(const char* prefix);

#endif
