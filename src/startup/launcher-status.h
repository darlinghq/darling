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

#ifndef _LAUNCHER_STATUS_H
#define _LAUNCHER_STATUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "launcher-mode.h"

// `darling status` reports what the launcher is, where it is installed, which mode it would run in
// and where it would get stuck, so that a launcher, a bug report or a user can ask instead of
// guessing. It only reads: it never creates or changes a prefix, never mounts anything and never
// changes any id, and it answers in every situation, including the ones where starting a container
// would be refused. `--json` is one object on standard output, with a newline, and every value a
// caller switches on is one of a fixed set of strings.
//
// The launcher fills the facts (darling.c gathers them from the environment, the prefix and the
// host); this file only formats them and provides the small probes the gathering needs, so that both
// halves stay testable without a Darling installation (tests/launcher/status.c).

// The version of the JSON document. A caller must refuse a schema it does not know.
#define LAUNCHER_STATUS_SCHEMA 1

// The most slices, emulators or warnings a status document carries.
#define LAUNCHER_STATUS_MAX_ITEMS 16

struct launcher_status_facts
{
	// The launcher itself.
	const char* branch;             // GIT_BRANCH at build time; may be NULL
	const char* commit;             // GIT_COMMIT_HASH at build time; may be NULL
	const char* installPrefix;      // the installation the launcher runs from; may be NULL
	const char* libexecPath;        // <installPrefix>/libexec/darling; may be NULL
	bool setuidInstall;             // the launcher binary carries the setuid bit

	// How the launcher was started and what it chose (see launcherSelectMode()).
	enum launcher_mode mode;
	const char* modeReason;         // "setuid-install", "DARLING_NONROOT", "DARLING_ROOTLESS",
	                                // "user-owned-install", "default-nonroot", "none"
	const char* privilege;          // "privileged", "privileged-not-root" or "unprivileged"

	// What this host allows, each as it was found (a false value is a fact, not a failure).
	bool usernsAllowed;             // unprivileged user namespaces are usable
	bool apparmorRestrictsUserns;   // kernel.apparmor_restrict_unprivileged_userns is on
	bool binfmtMachoRegistered;     // a Mach-O handler is registered with binfmt_misc
	bool muvmAvailable;             // muvm is on PATH
	bool fuseOverlayfsAvailable;    // the tool is on PATH and /dev/fuse can be opened

	// The prefix. prefixState is what darlingClassifyPrefix() found.
	const char* prefix;             // absolute; may be NULL when it could not be resolved
	const char* prefixError;        // why it could not be resolved; may be NULL
	const char* prefixState;        // "absent", "empty", "initialized", "uninitialized", "inspection-error"
	bool prefixOwnedByUser;         // the invoking user owns it
	bool prefixWritable;            // the invoking user may write it

	// The filesystem mode the prefix would be assembled in.
	const char* fsMode;             // "overlayfs", "fuse-overlayfs" or "copy"
	const char* fsModeSource;       // "DARLING_NOOVERLAYFS", "recorded", "nonroot" or "default"
	const char* recordedFsMode;     // what <prefix>/.darling-fsmode says, or NULL

	// The image the overlay reads from (the installation's libexec/darling).
	const char* imagePath;          // may be NULL
	bool imageExists;
	bool imageOwnedByUser;          // a root-owned image cannot be modified in the guest
	bool imageWritable;
	const char* const* slices;      // guest architectures found in the image; may be NULL
	size_t sliceCount;
	const char* const* emulators;   // the emulator backends installed beside the image; may be NULL
	size_t emulatorCount;

	// The container of this prefix, when one runs now.
	bool containerRunning;
	long containerPid;              // -1 when not running
	const char* containerMode;      // "root", "rootless" or "nonroot" as recorded; may be NULL
	const char* shellspawnSocket;   // path; may be NULL
	bool shellspawnSocketExists;

	// Anything the caller should know that is not a fact about one of the above. Each is a sentence.
	const char* const* warnings;
	size_t warningCount;
};

// Writes the JSON document for `facts` to `out`, one newline at the end. Every field is always
// present; an unknown value is null. Returns false only on a write error.
bool launcherStatusWriteJson(FILE* out, const struct launcher_status_facts* facts);

// The spelling of a mode in the JSON document and in the help text.
const char* launcherStatusModeName(enum launcher_mode mode);

// Escapes `text` into `buffer` for use inside a JSON string (without the enclosing quotes).
// Writes as much as fits and always terminates. Returns buffer.
char* launcherStatusEscape(const char* text, char* buffer, size_t size);

// The first line of `path`, without a trailing newline or carriage return, or false when the file
// cannot be read or its first line holds nothing. Used for <prefix>/.darling-fsmode and friends,
// where an empty file means "nothing recorded" rather than an empty value.
bool launcherStatusReadLine(const char* path, char* out, size_t size);

// The pid in the first line of `path`, or -1 when the file cannot be read or holds no positive number.
long launcherStatusReadPid(const char* path);

// Whether `name` is found in the PATH value `pathEnv` (NULL means "not found").
bool launcherStatusInPath(const char* name, const char* pathEnv);

// Whether the binfmt_misc directory `directory` holds a registered handler for Mach-O files: a file
// other than the "status" and "register" control files whose content names a Mach-O magic
// (\xcf\xfa\xed\xfe, \xce\xfa\xed\xfe, \xca\xfe\xba\xbe or \xbe\xba\xfe\xca) or an interpreter.
bool launcherStatusBinftmMachoRegistered(const char* directory);

// The first line of the system control `path` when it reads 1/0 as a boolean. `missing` is answered
// when the file does not exist (a kernel without the control allows the feature it controls).
bool launcherStatusReadBool(const char* path, bool missing);

// The architectures of the Mach-O fat file `path`, comma-separated ("i386,x86_64,ppc,arm64"), into
// `out`; an empty string for a thin file, a missing file or anything that is not a Mach-O. Test:
// tests/launcher/status.c builds a fat file itself.
bool launcherStatusFatSlices(const char* path, char* out, size_t size);

// The emulator backends in `directory` (libdarling-<name>.so), comma-separated, into `out`.
bool launcherStatusEmulatorBackends(const char* directory, char* out, size_t size);

#endif
