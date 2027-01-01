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

#include "LSIIgs.h"
#include "LSClassic.h"
#include "LSIIgsIconFile.h"
#include "iigs_file_type.h"
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

Boolean _LSIsIIgsApplicationURL(CFURLRef url)
{
	char name[PATH_MAX], path[PATH_MAX];
	struct stat st;
	uint16_t type, aux;
	uint8_t head[IIGS_LOAD_HEADER_SIZE];

	if (url == NULL || !CFURLGetFileSystemRepresentation(url, true, (UInt8 *) name, sizeof(name)))
		return FALSE;
	// The name and the companion that tell the type are those of the file itself, not of a symbolic link to it.
	if (realpath(name, path) == NULL || stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < (off_t) sizeof(head))
		return FALSE;

	int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return FALSE;
	Boolean result = _LSGetIIgsFileType(path, fd, &type, &aux) && type == IIGS_TYPE_S16
		&& pread(fd, head, sizeof(head), 0) == (ssize_t) sizeof(head)
		&& iigs_file_is_load(head, (uint64_t) st.st_size) && access(LS_IIGS_LAUNCHER, X_OK) == 0;
	close(fd);
	return result;
}

Boolean _LSIsSingleFileApplicationURL(CFURLRef url)
{
	return _LSIsClassicApplicationURL(url) || _LSIsIIgsApplicationURL(url);
}
