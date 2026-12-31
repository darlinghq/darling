// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_os_internal.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static size_t utf8_length(const uint8_t *from, size_t size, uint32_t *code)
{
	static const uint32_t least[] = {0, 0, 0x80, 0x800, 0x10000};
	uint8_t first = *from;
	size_t length = first < 0x80 ? 1 : first >> 5 == 6 ? 2 : first >> 4 == 14 ? 3 : first >> 3 == 30 ? 4 : 0;
	if (!length || length > size)
		return 0;
	*code = length == 1 ? first : first & (0x7fu >> length);
	for (size_t i = 1; i < length; ++i) {
		if (from[i] >> 6 != 2)
			return 0;
		*code = *code << 6 | (from[i] & 0x3fu);
	}
	return *code < least[length] || *code > 0x10ffff || (*code >= 0xd800 && *code < 0xe000) ? 0 : length;
}

/* A file system without letters above ASCII takes them for the ASCII ones: GS/OS clears the high bits of a pathname for it (GS/OS
 * Reference, chapter 6, Checking FST information). Names from the host are UTF-8, and a path that is not UTF-8 was not made from one.
 */
static const char *plain_path(const char *path, char plain[OS_PATH])
{
	size_t length = strnlen(path, OS_PATH), at = 0, size;
	uint32_t code;
	while (at < length && (size = utf8_length((const uint8_t *)path + at, length - at, &code)) != 0)
		at += size;
	if (at == length || length == OS_PATH)
		return path;
	for (at = 0; at <= length; ++at)
		plain[at] = (char)(path[at] & 0x7f);
	return strlen(plain) == length ? plain : path;
}

static unsigned char fold(unsigned char c)
{
	return c >= 'A' && c <= 'Z' ? (unsigned char)(c + ('a' - 'A')) : c;
}

bool os_equal(const char *left, const char *right)
{
	while (*left && fold((unsigned char)*left) == fold((unsigned char)*right)) {
		++left;
		++right;
	}
	return fold((unsigned char)*left) == fold((unsigned char)*right);
}

void os_uppercase(char *name)
{
	for (; *name; ++name) {
		if (*name >= 'a' && *name <= 'z')
			*name = (char)(*name - ('a' - 'A'));
	}
}

unsigned os_find_volume(const struct iigs_os *os, const char *name)
{
	for (unsigned i = 0; i < os->volume_count; ++i) {
		if (os_equal(os->volumes[i].name, name))
			return i + 1;
	}
	return 0;
}

unsigned os_find_device(const struct iigs_os *os, const char *name)
{
	for (unsigned i = 0; i < os->volume_count; ++i) {
		if (os_equal(os->volumes[i].device, name))
			return i + 1;
	}
	return 0;
}

static bool component(const char *name, size_t size)
{
	if (!size || size > OS_NAME || (name[0] == '.' && (size == 1 ||
		(size == 2 && name[1] == '.') || name[1] == '_')))
		return false;
	return !memchr(name, '/', size) && !memchr(name, ':', size);
}

/* GUESS: the end of a name that says the type of a file is not a part of the name for the guest. */
bool os_visible(const char *name, char visible[OS_NAME + 1])
{
	size_t length = strnlen(name, OS_NAME + 1);
	if (!component(name, length))
		return false;
	size_t shorter = iigs_file_type_suffix(name, NULL);
	if (shorter) {
		if (!component(name, shorter))
			return false;
		length = shorter;
	}
	memcpy(visible, name, length);
	visible[length] = 0;
	return true;
}

static unsigned prefix_number(const char *path, size_t length)
{
	if (!length)
		return 33;
	unsigned number = 0;
	for (size_t i = 0; i < length; ++i) {
		if (path[i] < '0' || path[i] > '9')
			return 33;
		number = number * 10u + (unsigned)(path[i] - '0');
		if (number > 31)
			return 34;
	}
	return number;
}

unsigned os_prefix_only(const char *path)
{
	size_t length = strcspn(path, ":/");
	return path[length] && !path[length + 1] ? prefix_number(path, length) : 33;
}

/* GS/OS Reference, Abstract File System, Prefix Designators and Pathnames. */
uint16_t os_expand(const struct iigs_os *os, const char *path, unsigned default_prefix,
	bool translate_device, char result[OS_PATH])
{
	char plain[OS_PATH];
	path = plain_path(path, plain);
	size_t length = strnlen(path, OS_PATH);
	if (!length || length == OS_PATH)
		return OS_SYNTAX;
	const char *first = path + strcspn(path, ":/");
	char separator = *first ? *first : ':';
	bool absolute = first == path;
	const char *part = path + absolute;
	const char *base = NULL;
	char boot[34];
	char device[OS_NAME + 1];
	if (!absolute && path[0] == '.' && path[1] && path[1] != '.' && path[1] != '_') {
		size_t size = (size_t)(first - path);
		if (!component(path, size) || size > 32)
			return OS_SYNTAX;
		memcpy(device, path, size);
		device[size] = 0;
		unsigned volume = os_find_device(os, device);
		if (!translate_device || !volume) {
			memcpy(result, device, size + 1);
			if (!*first)
				return 0;
			part = first + 1;
		} else {
			(void)snprintf(boot, sizeof(boot), ":%s", os->volumes[volume - 1].name);
			base = boot;
			part = *first ? first + 1 : first;
		}
	} else if (!absolute) {
		size_t size = (size_t)(first - path);
		unsigned number = *first ? prefix_number(path, size) : 33;
		if (number == 34)
			return OS_SYNTAX;
		if (*first && size == 1 && path[0] == '*') {
			if (!os->volume_count)
				return OS_VOLUME;
			(void)snprintf(boot, sizeof(boot), ":%s", os->volumes[0].name);
			base = boot;
			part = first + 1;
		} else {
			if (*first && size == 1 && path[0] == '@')
				number = IIGS_OS_USER_PREFIX;
			if (number <= IIGS_OS_USER_PREFIX)
				part = first + 1;
			else
				number = default_prefix;
			base = os->prefix[number];
			if (!base && number == 0)
				base = os->prefix[8];
			if (!base)
				return OS_SYNTAX;
		}
	}
	size_t used = 0;
	if (base) {
		used = strlen(base);
		memcpy(result, base, used);
		if (used && result[used - 1] == ':')
			--used;
	} else if (!absolute) {
		used = strlen(device);
	}
	if (absolute && !*part)
		return OS_SYNTAX;
	while (*part) {
		const char *end = strchr(part, separator);
		size_t size = end ? (size_t)(end - part) : strlen(part);
		/* A Linux filename cannot contain a slash even in a colon path. */
		if (!component(part, size) || size + 1 >= OS_PATH - used)
			return OS_SYNTAX;
		result[used++] = ':';
		memcpy(result + used, part, size);
		used += size;
		part += size;
		if (*part && !*++part) {
			if (used + 1 == OS_PATH)
				return OS_SYNTAX;
			result[used++] = ':';
		}
	}
	result[used] = 0;
	return 0;
}

uint16_t os_errno(int error)
{
	switch (error) {
	case ENOENT: return OS_FILE;
	case ENOTDIR: return OS_PATH_MISSING;
	case ELOOP: case ENAMETOOLONG: return OS_SYNTAX;
	case EEXIST: return OS_EXISTS;
	case ENOSPC: case EDQUOT: return OS_FULL;
	case EROFS: return OS_PROTECTED;
	case EACCES: case EPERM: return OS_ACCESS;
	case ENOTEMPTY: case EBUSY: return OS_BUSY;
	case ENFILE: case EMFILE: case ENOMEM: return OS_MEMORY;
	case EFBIG: case EOVERFLOW: return OS_RANGE;
	default: return OS_IO;
	}
}

static uint16_t lookup(int parent, char name[OS_NAME + 1], struct stat *st, bool *exists)
{
	if (fstatat(parent, name, st, AT_SYMLINK_NOFOLLOW) == 0) {
		*exists = true;
		return 0;
	}
	if (errno != ENOENT)
		return os_errno(errno);
	int fd = openat(parent, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
		return os_errno(errno);
	DIR *dir = fdopendir(fd);
	if (!dir) {
		uint16_t error = os_errno(errno);
		close(fd);
		return error;
	}
	uint16_t error = 0;
	char match[OS_NAME + 1] = "";
	bool exact = false;
	for (unsigned i = 0; i < OS_SCAN_MAX; ++i) {
		errno = 0;
		struct dirent *entry = readdir(dir);
		if (!entry) {
			if (errno)
				error = os_errno(errno);
			break;
		}
		char visible[OS_NAME + 1];
		if (os_visible(entry->d_name, visible) && os_equal(name, visible)) {
			bool literal_match = strcmp(visible, entry->d_name) == 0;
			/* Prefer an unsuffixed name, then a stable order for host collisions. */
			if (!match[0] || (literal_match && !exact) ||
				(literal_match == exact && strcmp(entry->d_name, match) < 0)) {
				strcpy(match, entry->d_name);
				exact = literal_match;
			}
		}
		if (i + 1 == OS_SCAN_MAX)
			error = OS_MEMORY;
	}
	closedir(dir);
	if (error || !match[0])
		return error;
	if (fstatat(parent, match, st, AT_SYMLINK_NOFOLLOW) < 0)
		return os_errno(errno);
	strcpy(name, match);
	*exists = true;
	return 0;
}

uint16_t os_resolve(const struct iigs_os *os, const char *path, struct os_location *location)
{
	*location = (struct os_location){.parent = -1};
	if (path[0] != ':' && path[0] != '.')
		return OS_SYNTAX;
	bool device = path[0] == '.';
	const char *start = path + !device;
	const char *next = strchr(start, ':');
	size_t size = next ? (size_t)(next - start) : strlen(start);
	char name[OS_NAME + 1];
	if (!component(start, size))
		return OS_SYNTAX;
	memcpy(name, start, size);
	name[size] = 0;
	unsigned number = device ? os_find_device(os, name) : os_find_volume(os, name);
	if (!number)
		return device ? OS_NO_DEVICE : OS_VOLUME;
	int parent = openat(os->volumes[number - 1].fd, ".",
		O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (parent < 0)
		return os_errno(errno);
	location->volume = number;
	start += size;
	uint16_t error = 0;
	if (!*start || !start[1]) {
		location->root = true;
		location->exists = true;
		strcpy(location->leaf, ".");
		if (fstat(parent, &location->stat) < 0)
			error = os_errno(errno);
	} else {
		while (*++start) {
			next = strchr(start, ':');
			size = next ? (size_t)(next - start) : strlen(start);
			if (!component(start, size)) {
				error = OS_SYNTAX;
				break;
			}
			memcpy(location->leaf, start, size);
			location->leaf[size] = 0;
			location->exists = false;
			error = lookup(parent, location->leaf, &location->stat, &location->exists);
			if (error)
				break;
			if (location->exists && (S_ISLNK(location->stat.st_mode) ||
				(!S_ISREG(location->stat.st_mode) && !S_ISDIR(location->stat.st_mode)) ||
				(S_ISREG(location->stat.st_mode) && location->stat.st_nlink != 1))) {
				error = OS_ACCESS;
				break;
			}
			if (!next || !next[1]) {
				location->trailing = next != NULL;
				if (location->exists && location->trailing && !S_ISDIR(location->stat.st_mode))
					error = OS_PATH_MISSING;
				break;
			}
			if (!location->exists || !S_ISDIR(location->stat.st_mode)) {
				error = OS_PATH_MISSING;
				break;
			}
			int child = openat(parent, location->leaf, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
			if (child < 0) {
				error = os_errno(errno);
				break;
			}
			if (!os_identity(child, &location->stat)) {
				close(child);
				error = OS_ACCESS;
				break;
			}
			close(parent);
			parent = child;
			start = next;
		}
	}
	if (error)
		close(parent);
	else
		location->parent = parent;
	return error;
}

bool os_identity(int fd, const struct stat *identity)
{
	struct stat st;
	return fstat(fd, &st) == 0 && st.st_dev == identity->st_dev && st.st_ino == identity->st_ino &&
		(S_ISDIR(st.st_mode) || (S_ISREG(st.st_mode) && st.st_nlink == 1));
}

int os_open_subject(const struct os_location *location, int flags)
{
	int fd = openat(location->parent, location->leaf, flags | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
	if (fd >= 0 && !os_identity(fd, &location->stat)) {
		close(fd);
		errno = EACCES;
		return -1;
	}
	return fd;
}
