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

#include "LSClassic.h"
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * An application of the classic system is a single file. Its Finder type is 'APPL' (Launch Services
 * Programming Guide: an application is a bundle or a file of that type). What it runs is in its resource
 * fork, as CODE resources (68k), DRVR resources (desk accessories), or a cfrg resource naming a code fragment (PowerPC), or is a PEF container
 * (the "Joy!peff" header) in its data fork. The Finder information and the resource fork are read through
 * the File Manager, which keeps both as extended attributes.
 */

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}

static uint32_t be16(const uint8_t *p)
{
	return ((uint32_t) p[0] << 8) | p[1];
}

static Boolean data_fork_is_pef(const char *path)
{
	uint8_t head[8];
	int fd = open(path, O_RDONLY);
	ssize_t n;

	if (fd < 0)
		return FALSE;
	n = read(fd, head, sizeof(head));
	close(fd);
	return n == (ssize_t) sizeof(head) && memcmp(head, "Joy!peff", 8) == 0;
}

static Boolean read_fork_at(FSIORefNum fork, SInt64 offset, void *buffer, ByteCount length)
{
	ByteCount actual = 0;

	return FSReadFork(fork, fsFromStart, offset, length, buffer, &actual) == noErr && actual == length;
}

/* The resource map is at the offset the file header gives; its type list holds one entry per resource type, whose reference
   list holds the ID and the data's offset of each resource (Inside Macintosh: More Macintosh Toolbox, "Resource File
   Format"). Finds the first of the types, and of it the resource with the ID; with data, its first length bytes are read. */
static Boolean find_resource(const FSRef *ref, const char *const *types, int type_count, int id, uint8_t *data, uint32_t length)
{
	HFSUniStr255 name;
	FSIORefNum fork;
	SInt64 size;
	uint8_t head[16];
	uint32_t data_offset, map_offset, map_length;
	uint8_t *map = NULL;
	Boolean found = FALSE;

	if (FSGetResourceForkName(&name) != noErr || FSOpenFork(ref, name.length, name.unicode, fsRdPerm, &fork) != noErr)
		return FALSE;
	if (FSGetForkSize(fork, &size) != noErr || size < (SInt64) sizeof(head) || !read_fork_at(fork, 0, head, sizeof(head)))
		goto out;
	data_offset = be32(head);
	map_offset = be32(head + 4);
	map_length = be32(head + 12);
	if (map_length < 28 || map_offset > size || map_length > size - map_offset)
		goto out;
	map = malloc(map_length);
	if (map == NULL || !read_fork_at(fork, map_offset, map, map_length))
		goto out;

	uint32_t list = be16(map + 24);

	if (list + 2 <= map_length)
	{
		uint32_t count = (be16(map + list) + 1) & 0xFFFF;

		for (uint32_t i = 0; !found && i < count && list + 2 + 8 * (i + 1) <= map_length; i++)
		{
			const uint8_t *type = map + list + 2 + 8 * i;
			int wanted = 0;

			while (wanted < type_count && memcmp(type, types[wanted], 4) != 0)
				wanted++;
			if (wanted == type_count)
				continue;
			if (data == NULL)
			{
				found = TRUE;
				break;
			}

			uint32_t resources = be16(type + 4) + 1, first = list + be16(type + 6);

			for (uint32_t r = 0; r < resources && first + 12 * (r + 1) <= map_length; r++)
			{
				const uint8_t *entry = map + first + 12 * r;
				uint8_t stored[4];

				if ((int16_t) be16(entry) != id)
					continue;

				SInt64 at = (SInt64) data_offset + (be32(entry + 4) & 0xFFFFFF);

				found = read_fork_at(fork, at, stored, sizeof(stored)) && be32(stored) >= length
					&& read_fork_at(fork, at + 4, data, length);
				break;
			}
		}
	}
out:
	free(map);
	FSCloseFork(fork);
	return found;
}

static Boolean resource_fork_has_code(const FSRef *ref)
{
	static const char *const code[] = { "CODE", "cfrg", "DRVR" };

	return find_resource(ref, code, 3, 0, NULL, 0);
}

Boolean _LSClassicTakesAppleEvents(CFURLRef url)
{
	static const char *const carbon[] = { "carb", "plst" }, *const size[] = { "SIZE" };
	char path[PATH_MAX];
	FSRef ref;
	uint8_t flags[2];

	if (url == NULL || !CFURLGetFileSystemRepresentation(url, true, (UInt8 *) path, sizeof(path))
			|| FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr)
		return FALSE;
	if (find_resource(&ref, carbon, 2, 0, NULL, 0))
		return TRUE;
	/* 'SIZE' 0 (and 1) hold the user's choice and go before 'SIZE' -1, the developer's (Inside Macintosh: Processes,
	   "The Size Resource"); isHighLevelEventAware is the bit 0x0040 of the flags */
	for (int id = 1; id >= -1; id--)
		if (find_resource(&ref, size, 1, id, flags, sizeof(flags)))
			return (be16(flags) & 0x0040) != 0;
	return FALSE;
}

/* A file with classic code: a regular file whose data fork is a PEF container or whose resource fork has CODE or cfrg resources. The Finder type does not
   matter to the Process Manager, which runs the code of the file it is told to launch. */
Boolean _LSIsClassicProgramURL(CFURLRef url)
{
	char path[PATH_MAX];
	struct stat st;
	FSRef ref;

	if (url == NULL || !CFURLGetFileSystemRepresentation(url, true, (UInt8 *) path, sizeof(path)))
		return FALSE;
	if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
		return FALSE;
	if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr)
		return FALSE;
	return data_fork_is_pef(path) || resource_fork_has_code(&ref);
}

Boolean _LSIsClassicApplicationURL(CFURLRef url)
{
	char path[PATH_MAX];
	FSRef ref;
	FSCatalogInfo info;

	if (url == NULL || !CFURLGetFileSystemRepresentation(url, true, (UInt8 *) path, sizeof(path)))
		return FALSE;
	if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) != noErr ||
			FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) != noErr)
		return FALSE;
	/* A desk accessory's own file has type 'dfil' (Inside Macintosh: Devices, "Writing a Desk Accessory"). The
	   suitcases of Font/DA Mover have type 'DFIL' and creator 'DMOV', the codes its documented build commands set
	   (MPW: "Rez -c DMOV -t DFIL"). */
	OSType type, creator;
	memcpy(&type, info.finderInfo, sizeof(type));
	memcpy(&creator, (const uint8_t *)info.finderInfo + 4, sizeof(creator));
	if (type != 'APPL' && type != 'dfil' && !(type == 'DFIL' && creator == 'DMOV'))
		return FALSE;
	return _LSIsClassicProgramURL(url);
}
