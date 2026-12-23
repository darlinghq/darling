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

#ifndef _LAUNCHER_MODE_H
#define _LAUNCHER_MODE_H

#include <stdbool.h>
#include <stddef.h>

// How the launcher runs the container.
enum launcher_mode
{
	// Started with root's power (installed setuid root, or run by root): namespaces,
	// mounts and the PID namespace are made as root.
	LAUNCHER_MODE_ROOT,
	// No setuid: the launcher's child makes a user namespace (with the user mapped
	// to a single id), a mount namespace and a UTS namespace of its own.
	LAUNCHER_MODE_ROOTLESS,
	// No setuid and no namespaces at all; the prefix is a plain copy. For hosts that
	// do not allow user namespaces.
	LAUNCHER_MODE_NONROOT,
	// Not setuid, and no unprivileged mode was asked for.
	LAUNCHER_MODE_NONE,
};

// Whether the launcher was started with privileges, from the kernel's facts about it.
enum launcher_privilege
{
	// No root ids, no secure exec, no capabilities: an ordinary user's process.
	LAUNCHER_UNPRIVILEGED,
	// Effective uid 0 (setuid root, or run by root).
	LAUNCHER_PRIVILEGED,
	// Privileged in some way, but not with effective uid 0: for instance a set-group-ID
	// or file-capability install, or capabilities passed down as ambient ones. The root
	// mode needs uid 0 and the unprivileged modes must not run with privileges, so the
	// launcher refuses to run.
	LAUNCHER_PRIVILEGED_NOT_ROOT,
};

// Classifies the launcher. euidRoot: the effective uid is 0. secureExec: the kernel
// marked the exec secure (AT_SECURE: set-user-ID, set-group-ID or file capabilities
// took effect, or an LSM asked for it). capabilities: the effective or permitted
// capability set is not empty. Any of them makes the launcher privileged; the
// environment plays no part.
enum launcher_privilege launcherClassifyPrivilege(bool euidRoot, bool secureExec, bool capabilities);

// Whether a DARLING_NONROOT or DARLING_ROOTLESS setting enables its mode: a value that starts with
// '1', 't' or 'T'. Any other value, including an empty one, does not.
bool launcherSettingEnabled(const char* value);

// Chooses the mode from whether the process has root's power and from the
// DARLING_NONROOT and DARLING_ROOTLESS settings (a value starting with '1', 't' or
// 'T' enables one; DARLING_NONROOT wins if both are set).
//
// The settings are looked at only when the launcher is not privileged. A privileged
// process (see launcherClassifyPrivilege()) is always in the root mode, whatever the
// environment says: the environment is the user's, and must not be able to turn
// a privileged launcher into a different one. An unprivileged process can do
// whatever either unprivileged mode does by itself, so letting its environment
// choose between them gives it nothing.
//
// With no setting, an unprivileged launcher built for Android (defaultNonRoot)
// runs in the non-root mode, since such hosts do not allow the setuid install or
// user namespaces; any other host gets LAUNCHER_MODE_NONE.
enum launcher_mode launcherSelectMode(bool privileged, const char* nonRoot, const char* rootless, bool defaultNonRoot);

// The installation prefix to run from. The root mode always uses compiledPrefix.
// An unprivileged launcher may be installed anywhere (an Android app's private
// directory, say), so it takes the prefix from the path of its own executable
// (exePath, which must end in "/<bindir>/darling" and be absolute), and falls back to
// compiledPrefix. Writes the result into out; returns false if it does not fit.
bool launcherInstallPrefix(enum launcher_mode mode, const char* compiledPrefix, const char* exePath, char* out, size_t size);

// The user name to give the container for uid. login is what getpwuid(uid) found
// (NULL if nothing), userEnv and lognameEnv are $USER and $LOGNAME, userEnvIsUid and
// lognameEnvIsUid say whether the passwd entry of that name has this uid, and fallback
// is the controlling terminal's login name. The first usable name wins in that order;
// an environment name is taken only when its entry has the uid, so it cannot make the
// container name another account. Returns NULL when none is usable.
const char* launcherPickLoginName(const char* login, const char* userEnv, bool userEnvIsUid,
	const char* lognameEnv, bool lognameEnvIsUid, const char* fallback);

// Whether a container has run from the prefix: the server's log, which it makes only after it
// has assembled the prefix, is in it. Yes if that cannot be told.
bool launcherPrefixWasUsed(const char* prefix);

// The filesystem mode to try, without asking, after the prefix could not be assembled in
// failed: the mode recorded in the prefix ("overlayfs", "fuse-overlayfs" or "copy"), or NULL
// or anything else for none recorded, which is the kernel's overlayfs. The kernel's overlayfs
// fails where the prefix's filesystem cannot be an upper layer (another overlay, as a
// container's root file system is, or a network file system); fuse-overlayfs is next when it
// can run here (fuseOverlayfsUsable: the tool is found and /dev/fuse can be opened), then the
// copy, which works anywhere. Returns NULL after the copy: there is nothing left to try.
const char* launcherNextFsMode(const char* failed, bool fuseOverlayfsUsable);

#endif
