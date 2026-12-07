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

#ifndef _LAUNCHER_WORKDIR_H
#define _LAUNCHER_WORKDIR_H

#include <stdbool.h>
#include <sys/stat.h>
#include <sys/types.h>

// Removing a prefix's overlay work directory (`darling remove-workdir`).
//
// The launcher creates "<prefix>.workdir" next to the prefix as the user (older launchers created it as
// root), and darlingserver makes a "private" directory in it that only root can use, where overlayfs and
// fuse-overlayfs keep their own "work" directory (mode 000, root's). The user cannot remove those, so a
// prefix that is deleted leaves them behind. Root removes what root made in there, and the user removes
// the rest:
//
//   1. as the user: launcherOpenWorkdir() opens the parent and the work directory without following a
//      link and checks the work directory is the user's, or root's and writable by nobody else, and that
//      the user could remove it from its parent (they can write to it, and the sticky bit allows it);
//   2. as root: launcherEmptyWorkdir() removes, relative to that descriptor and never following a link
//      or leaving the work directory's mount, only what overlayfs and darlingserver leave there: a
//      root-only "private" directory that holds nothing but overlayfs's root-only "work" and "index"
//      directories, and in a work directory of root's (an older launcher's, which overlayfs used
//      directly) also such "work" and "index" directories. Anything else stays for step 3, so that a
//      directory of root's that the user renames to "<something>.workdir" is not emptied for them;
//   3. as the user: launcherRemoveTree() removes what is left, and the work directory itself.

// Whether a user of uid, who can write to the directory described by parent, may remove the entry described by
// entry from it: always, unless the directory is sticky and neither of them owns it.
bool launcherMayUnlink(const struct stat* parent, const struct stat* entry, uid_t uid);

// Opens the parent of "<prefix>.workdir" (into *parentFd, O_PATH) and the work directory in it (into
// *workFd, O_RDONLY, no link followed) and fstat()s the latter into *st; its name in the parent goes
// into name. Returns 0, or an errno value (ENOENT: no work directory; EPERM: one the launcher must not
// touch: not a directory, or owned by someone else, or root's but writable by group or others, or one the user
// could not remove from its parent).
int launcherOpenWorkdir(const char* prefix, uid_t uid, int* parentFd, int* workFd, char* name, size_t nameSize, struct stat* st);

// Removes everything below the directory dirFd (not the directory itself), without following links
// and without entering another filesystem or mount. Returns 0, or the errno value of the first failure (the
// rest is still tried).
int launcherRemoveTreeContents(int dirFd);

// Whether st is a directory that overlayfs or darlingserver leaves in a work directory: owner's (root's),
// with no permissions for group or others, on the filesystem dev.
bool launcherIsOverlayDir(const struct stat* st, dev_t dev, uid_t owner);

// Step 2 above, as root. Returns 0, or an errno value (EPERM: the work directory is neither the user's
// nor root's).
int launcherEmptyWorkdir(int workFd, const struct stat* st, uid_t uid);

// launcherEmptyWorkdir() with owner in place of root as the owner of what step 2 removes (for the tests,
// which run without root).
int launcherEmptyWorkdirOf(int workFd, const struct stat* st, uid_t uid, uid_t owner);

// Removes the entry name of parentFd and everything below it, without following links. Returns 0 (also
// when it is already gone), or an errno value.
int launcherRemoveTree(int parentFd, const char* name);

#endif
