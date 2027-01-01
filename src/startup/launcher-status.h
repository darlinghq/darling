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

#include "launcher-marker.h"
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
	bool bwrapAvailable;            // bubblewrap where the optional sandbox would look for it
	const char* bwrapPath;          // and where that is; may be NULL

	// The sandbox the launcher runs in, when it is in one it can name. Only flatpak is known: it
	// says so in /.flatpak-info, and a launcher that knows it is in one can stop asking the host's
	// controls what the sandbox will allow.
	const char* sandboxType;        // "flatpak", or NULL when not in a sandbox it can name
	const char* sandboxAppId;       // the application (or runtime) the sandbox runs; may be NULL
	const char* sandboxInstanceId;  // flatpak's instance id of this run; may be NULL
	const char* sandboxVersion;     // the flatpak that started it; may be NULL
	bool sandboxRuntimeRef;         // a runtime ref was run rather than an application
	bool sandboxMultiarch;          // the sandbox allows the i386 architecture (32-bit programs)

	// The session the container would get. It is all read from the environment the launcher passes on
	// (see launcher-env.c), so what is reported is what the guest would be given: a launcher asks this
	// before starting a GUI or an audio client, and a bug report needs it to say what was there.
	const char* xdgRuntimeDir;      // XDG_RUNTIME_DIR; may be NULL
	bool displayX11;                // DISPLAY is set
	bool displayWayland;            // WAYLAND_DISPLAY is set
	const char* displayBackend;     // "wayland", "x11" or NULL: what the guest's own rule picks
	const char* displaySource;      // "DARLING_APPKIT_BACKEND", "WAYLAND_DISPLAY", "DISPLAY" or NULL
	const char* pulseServer;        // PULSE_SERVER; may be NULL
	const char* pulseRuntimePath;   // the directory the container's PULSE_RUNTIME_PATH names; may be NULL
	const char* pulseCookie;        // the cookie the container's PULSE_COOKIE names; may be NULL
	bool pulseCookieExists;
	const char* pipewireRemote;     // PIPEWIRE_REMOTE; may be NULL
	const char* pipewireSocket;     // <XDG_RUNTIME_DIR>/pipewire-0; may be NULL
	bool pipewireSocketExists;
	const char* dbusAddress;        // DBUS_SESSION_BUS_ADDRESS; may be NULL
	const char* dbusSocket;         // the unix socket of that address; may be NULL
	bool dbusSocketExists;

	// The prefix. prefixState is what darlingClassifyPrefix() found.
	const char* prefix;             // absolute; may be NULL when it could not be resolved
	const char* prefixError;        // why it could not be resolved; may be NULL
	const char* prefixState;        // "absent", "empty", "initialized", "uninitialized", "inspection-error"
	bool prefixOwnedByUser;         // the invoking user owns it
	bool prefixWritable;            // the invoking user may write it
	struct launcher_marker marker;  // what the prefix's marker file says (launcher-marker.h)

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
	const char* guestUser;          // the name the container gives this user; may be NULL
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

// The bubblewrap the optional sandbox would use: the first `bwrap` on `pathList` (a colon-separated
// list of directories; empty and relative components are skipped) that is a regular file owned by
// root, executable, and writable by neither group nor others. This is the rule darlingserver applies
// (BwrapSandbox::findBubblewrap() in darlingserver/src/bwrap-sandbox.cpp, on the fixed list the
// server passes to it), and the two have to agree: a `darling status` that offered a sandbox the
// container would refuse is worse than one that does not know. Writes the path into `out` and
// returns true when there is one.
bool launcherStatusFindBubblewrap(const char* pathList, char* out, size_t size);

// Whether `path` is a socket. A missing path, or one that is something else, is false.
bool launcherStatusPathIsSocket(const char* path);

// The display backend the guest's own code picks from the environment, and which rule picked it:
// "wayland"/"x11" and "DARLING_APPKIT_BACKEND"/"WAYLAND_DISPLAY"/"DISPLAY", or NULL for both when
// the environment names no display. This is WaylandBackendSelected() in cocotron
// (CoreGraphics/WaylandSupport/WaylandLibrary.m) without its DisplayBackend preference step, which
// only the guest can read: the environment is what this can answer for.
void launcherStatusDisplayBackend(const char* requested, const char* x11, const char* wayland,
	const char** backend, const char** source);

// The path of the unix socket in a DBus address ("unix:path=/x", with further keys allowed), into
// `out`; false for anything else, including an abstract socket, which has no path to look at.
bool launcherStatusDbusSocket(const char* address, char* out, size_t size);

// Whether the binfmt_misc directory `directory` holds a registered handler for Mach-O files: a file
// other than the "status" and "register" control files whose content names a Mach-O magic
// (\xcf\xfa\xed\xfe, \xce\xfa\xed\xfe, \xca\xfe\xba\xbe or \xbe\xba\xfe\xca) or an interpreter.
bool launcherStatusBinftmMachoRegistered(const char* directory);

// The first line of the system control `path` when it reads 1/0 as a boolean. `missing` is answered
// when the file does not exist (a kernel without the control allows the feature it controls).
bool launcherStatusReadBool(const char* path, bool missing);

// A Flatpak application sandbox, as the launcher can see it from inside one. flatpak writes its
// own description of the sandbox to /.flatpak-info for every process it starts, and that file is
// the only thing that says so from in there: the /proc and the /sys a sandbox shows are the host's,
// so what the sandbox really takes away — flatpak's seccomp filter and bubblewrap's
// --disable-userns, which refuse unshare() and mount() whatever the host allows — cannot be read
// from a control file. What can be read is which sandbox this is and what it was granted.
struct launcher_flatpak_info
{
	// The application that is running, or the runtime when a runtime ref was run (`flatpak run
	// --command=… <runtime>`). Empty when the file does not name one.
	char appId[128];
	// flatpak's id of this run, and the flatpak that made it. Empty when the file does not say.
	char instanceId[32];
	char version[32];
	// The sandbox runs a runtime ref rather than an application.
	bool runtimeRef;
	// The sandbox allows the i386 architecture: flatpak's multiarch feature, either in the
	// application's own context or, for a runtime ref, among the arguments of the run. Without it
	// flatpak's seccomp filter answers a 32-bit process with SIGSYS.
	bool multiarch;
};

// Reads the Flatpak sandbox description at `path` (/.flatpak-info inside a sandbox; a parameter so
// that tests can point it at a file of their own). Returns false when there is nothing to read
// there or nothing in it says it is a flatpak sandbox; `info` is cleared first. A line without
// '=', a section or a key this does not know and a comment are ignored, and a value longer than
// its field is cut off.
bool launcherStatusFlatpakInfo(const char* path, struct launcher_flatpak_info* info);

// The architectures of the Mach-O fat file `path`, comma-separated ("i386,x86_64,ppc,arm64"), into
// `out`; an empty string for a thin file, a missing file or anything that is not a Mach-O. Test:
// tests/launcher/status.c builds a fat file itself.
bool launcherStatusFatSlices(const char* path, char* out, size_t size);

// The `count` names in `items`, comma-separated ("i386,x86_64,ppc,arm64"), into `out`, and "none"
// when there are none. Returns false, leaving an empty string, when they do not fit: the human
// output can then say from the return what it could not list.
bool launcherStatusJoinList(char* out, size_t size, const char* const* items, size_t count);

// The emulator backends in `directory` (libdarling-<name>.so), comma-separated, into `out`.
bool launcherStatusEmulatorBackends(const char* directory, char* out, size_t size);

#endif
