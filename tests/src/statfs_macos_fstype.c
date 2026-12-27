/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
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

/*
 * The startup volume is reported by its macOS file system type, "apfs" (observed on macOS 10.14.4 and 26.7.3; "hfs"
 * on a Mac that still starts from HFS+), with the file system subtype 1 for apfs, in statfs(), getfsstat() and
 * getattrlist(), and with persistent object IDs, symbolic links and hard links in ATTR_VOL_CAPABILITIES. /dev is
 * "devfs". Prints PASS and exits 0.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/mount.h>
#include <unistd.h>

static int failures;

#define EXPECT(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static void check_volume(const char* path, const char* what)
{
	struct statfs fs;

	if (statfs(path, &fs) != 0)
	{
		EXPECT(0, "statfs %s: %s", path, strerror(errno));
		return;
	}
	int apfs = strcmp(fs.f_fstypename, "apfs") == 0;
	EXPECT(apfs || strcmp(fs.f_fstypename, "hfs") == 0, "%s: f_fstypename %s", what, fs.f_fstypename);
	EXPECT(!apfs || fs.f_fssubtype == 1, "%s: f_fssubtype %u", what, fs.f_fssubtype);

	struct attrlist al = { .bitmapcount = ATTR_BIT_MAP_COUNT, .volattr = ATTR_VOL_INFO | ATTR_VOL_CAPABILITIES };
	struct { uint32_t length; vol_capabilities_attr_t caps; } __attribute__((packed)) out;
	// macOS 10.14 answers volume attributes only for the mount point itself
	if (getattrlist(fs.f_mntonname, &al, &out, sizeof(out), 0) != 0)
	{
		EXPECT(0, "%s: getattrlist: %s", what, strerror(errno));
		return;
	}
	const uint32_t want = VOL_CAP_FMT_PERSISTENTOBJECTIDS | VOL_CAP_FMT_SYMBOLICLINKS | VOL_CAP_FMT_HARDLINKS;
	EXPECT((out.caps.capabilities[VOL_CAPABILITIES_FORMAT] & out.caps.valid[VOL_CAPABILITIES_FORMAT] & want) == want,
		"%s: capabilities %08x valid %08x", what, out.caps.capabilities[0], out.caps.valid[0]);
}

int main(void)
{
	check_volume("/", "root");
	check_volume("/usr/bin", "/usr/bin");
	check_volume("/private/tmp", "/private/tmp");

	struct statfs* list;
	int n = getmntinfo(&list, MNT_NOWAIT);
	EXPECT(n > 0, "getmntinfo: %s", strerror(errno));
	if (n > 0)
	{
		struct statfs root;
		statfs("/", &root);
		EXPECT(strcmp(list[0].f_mntonname, "/") == 0 && strcmp(list[0].f_fstypename, root.f_fstypename) == 0
			&& list[0].f_fssubtype == root.f_fssubtype, "getfsstat: %s %s", list[0].f_mntonname, list[0].f_fstypename);
	}

	struct statfs dev;
	EXPECT(statfs("/dev", &dev) == 0 && strcmp(dev.f_fstypename, "devfs") == 0, "/dev: %s", dev.f_fstypename);

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
