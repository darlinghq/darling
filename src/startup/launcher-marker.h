/*
This file is part of Darling.

Copyright (C) 2026 Darling Developers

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

#ifndef _LAUNCHER_MARKER_H
#define _LAUNCHER_MARKER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/types.h>

#include "prefix-state.h"

// A prefix says what it is in two ways, and both are honoured.
//
// The marker <prefix>/.darling-prefix is what a prefix made by this launcher carries: a small JSON
// object naming the launcher that made it and when, so that a prefix manager can tell prefixes apart
// and a bug report can say which build created one.
//
// Prefixes made before the marker existed carry the markers prefix-state.h already classifies: /var,
// /private/etc/passwd, /private/etc/master.passwd, /private/etc/group, /Volumes, /usr and /var/run.
// Those are recognized exactly as they were, so an older prefix keeps working and needs no
// migration; `darling prefix update` adopts the marker for it, once, without touching anything else.

#define LAUNCHER_MARKER_NAME "/.darling-prefix"
#define LAUNCHER_MARKER_SCHEMA 1

// How a path looks to the launcher: a prefix it can run, an empty directory a prefix can be made in,
// or something else (including a non-empty directory that is not a prefix, which is never touched).
enum launcher_prefix_kind
{
	LAUNCHER_PREFIX_KIND_DARLING,
	LAUNCHER_PREFIX_KIND_EMPTY,
	LAUNCHER_PREFIX_KIND_NONE,
};

struct launcher_marker
{
	bool present;      // a marker file is there
	bool unreadable;   // ... but could not be read
	int schema;        // LAUNCHER_MARKER_SCHEMA, or 0 for a file that is not a marker we know
	char createdBy[128]; // what made the prefix; empty when unknown
	long created;      // when, in seconds since the epoch; 0 when unknown
};

// The name of a kind, as `darling prefix detect --json` reports it: "darling", "empty" or "none".
const char* launcherPrefixKindName(enum launcher_prefix_kind kind);

// The kind of a prefix from what the launcher classified (prefix-state.h) and whether a marker is
// there. A marker alone makes a path a Darling prefix, which is how a half-set-up prefix is still
// recognized as one; without a marker the classification decides, which is how older prefixes stay
// recognized.
enum launcher_prefix_kind launcherPrefixKind(enum darling_prefix_state state, bool markerPresent);

// Whether `darling prefix delete` may remove this prefix. Only a Darling prefix, and only when the
// caller asked for it: a directory that is not one is never deleted by this command.
bool launcherPrefixDeletable(enum launcher_prefix_kind kind, bool force);

// Reads the marker of `prefix`. A missing file is not an error (present stays false); a file that
// cannot be read is reported through unreadable, and one that is not a marker we know through
// schema == 0, so that the caller can say which it is instead of guessing.
void launcherMarkerRead(const char* prefix, struct launcher_marker* marker);

// Writes the marker, unless one is already there: what made a prefix and when does not change. The
// file is written as the invoking user (the prefix is theirs).
bool launcherMarkerWrite(const char* prefix, const char* createdBy, long created);

// The marker as JSON, for the --json output of the prefix commands. `indent` is prefixed to the
// object's fields, so the caller can nest it.
void launcherMarkerWriteJson(FILE* out, const struct launcher_marker* marker, const char* indent);

// Removes the directory tree at `path` as the user `uid`, who must own it: openat-based, never
// following a symbolic link, staying on one filesystem, and only unlinking entries that user may
// unlink (the sticky-directory rule the launcher uses for work directories). `path` itself is
// removed too. Returns 0, or the errno of the first thing that could not be removed. A symbolic link
// at `path` is refused (a prefix is a directory).
int launcherPrefixRemoveTree(const char* path, uid_t uid);

#endif
