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

#include "LSIIgsIconFile.h"
#include "iigs_file_type.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>

enum { kMaxDirectories = 8, kMaxIconFiles = 64, kMaxParents = 16 };

struct FileMetadata {
	char visible[NAME_MAX + 1];
	uint16_t type, aux;
	int hasCompanion;
	struct stat companion;
};

struct IconFile {
	char name[NAME_MAX + 1];
	struct stat stamp;
	struct FileMetadata metadata;
	uint8_t *bytes;
	struct IIgsIconFile index;
};

struct IconDirectory {
	struct stat stamp;
	size_t count;
	int valid;
	struct IconFile files[kMaxIconFiles];
};

static pthread_mutex_t cacheLock = PTHREAD_MUTEX_INITIALIZER;
static struct IconDirectory *cache[kMaxDirectories];

#if defined(__APPLE__)
#define MODTIME(st) ((st)->st_mtimespec)
#define CHTIME(st) ((st)->st_ctimespec)
#else
#define MODTIME(st) ((st)->st_mtim)
#define CHTIME(st) ((st)->st_ctim)
#endif

static int sameTime(struct timespec a, struct timespec b)
{
	return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec;
}

static int sameNode(const struct stat *a, const struct stat *b)
{
	return a->st_dev == b->st_dev && a->st_ino == b->st_ino;
}

static int sameStamp(const struct stat *a, const struct stat *b)
{
	// Finder information can change without a write to the data fork.
	return sameNode(a, b) && a->st_size == b->st_size &&
		sameTime(MODTIME(a), MODTIME(b)) && sameTime(CHTIME(a), CHTIME(b));
}

static int fileOrder(const struct IconFile *left, const struct IconFile *right)
{
	const char *a = left->metadata.visible, *b = right->metadata.visible;
	int aFirst = strcmp(a, "Finder.Icons") == 0 ? 2 : LSIIgsNameOrder(a, "Finder.Icons") == 0;
	int bFirst = strcmp(b, "Finder.Icons") == 0 ? 2 : LSIIgsNameOrder(b, "Finder.Icons") == 0;
	if (aFirst != bFirst)
		return bFirst - aFirst;
	int order = LSIIgsNameOrder(a, b);
	if (!order)
		order = strcmp(a, b);
	return order ? order : strcmp(left->name, right->name);
}

static int readAt(int fd, uint8_t *bytes, size_t length, off_t offset)
{
	while (length) {
		ssize_t n = pread(fd, bytes, length, offset);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			return 0;
		length -= (size_t) n;
		bytes += n;
		offset += n;
	}
	return 1;
}

static int readProDOSInfo(int fd, uint64_t length, uint8_t bytes[IIGS_PRODOS_INFO_SIZE])
{
	uint8_t header[kAppleDoubleHeader];
	uint8_t table[kMaxAppleDoubleEntries * kAppleDoubleEntry];
	if (length < sizeof(header) || !readAt(fd, header, sizeof(header), 0))
		return 0;
	size_t tableLength = LSIIgsAppleDoubleTableSize(header, length);
	if (!tableLength || !readAt(fd, table, tableLength, kAppleDoubleHeader))
		return 0;
	uint32_t offset = LSIIgsProDOSInfoOffset(table, tableLength, length);
	return offset && readAt(fd, bytes, IIGS_PRODOS_INFO_SIZE, (off_t) offset);
}

static int openCompanion(int directory, const char *path, size_t prefix, size_t length)
{
	char companion[PATH_MAX];
	if (length > NAME_MAX - 2 || prefix + length > sizeof(companion) - sizeof("._"))
		return -1;
	memcpy(companion, path, prefix);
	memcpy(companion + prefix, "._", 2);
	memcpy(companion + prefix + 2, path + prefix, length + 1);
	return openat(directory, companion, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
}

static int sameCompanion(const struct FileMetadata *a, const struct FileMetadata *b)
{
	return a->hasCompanion == b->hasCompanion &&
		(!a->hasCompanion || sameStamp(&a->companion, &b->companion));
}

static int finderCodes(int fd, uint8_t codes[IIGS_FINDER_TYPE_SIZE])
{
	uint8_t info[32];
#if defined(__APPLE__)
	ssize_t length = fgetxattr(fd, "com.apple.FinderInfo", info, sizeof(info), 0, 0);
#else
	ssize_t length = fgetxattr(fd, "user.com.apple.FinderInfo", info, sizeof(info));
#endif
	if (length < IIGS_FINDER_TYPE_SIZE)
		return 0;
	memcpy(codes, info, IIGS_FINDER_TYPE_SIZE);
	return 1;
}

// Use the same metadata rules for a lookup target and a file that supplies icons. The Finder codes are those of the open file,
// unless the caller has them.
static int fileMetadata(int directory, const char *path, int fd, const uint8_t *codes,
	const struct FileMetadata *known, struct FileMetadata *metadata)
{
	const char *slash = strrchr(path, '/');
	const char *name = slash ? slash + 1 : path;
	size_t length = strnlen(name, NAME_MAX + 1);
	if (!length || length > NAME_MAX || strncmp(name, "._", 2) == 0 || strchr(name, ':'))
		return 0;
	size_t visibleLength = iigs_file_type_suffix(name, NULL);
	if (!visibleLength)
		visibleLength = length;
	if ((visibleLength == 1 && name[0] == '.') ||
			(visibleLength == 2 && memcmp(name, "..", 2) == 0))
		return 0;
	memcpy(metadata->visible, name, visibleLength);
	metadata->visible[visibleLength] = '\0';

	int companion = openCompanion(directory, path, (size_t) (name - path), length);
	metadata->hasCompanion = companion >= 0 && fstat(companion, &metadata->companion) == 0 &&
		S_ISREG(metadata->companion.st_mode) && metadata->companion.st_size >= 0;
	if (known && sameCompanion(known, metadata)) {
		*metadata = *known;
		if (companion >= 0)
			close(companion);
		return 1;
	}

	uint8_t proDOS[IIGS_PRODOS_INFO_SIZE], finder[IIGS_FINDER_TYPE_SIZE];
	int hasProDOS = 0;
	if (metadata->hasCompanion) {
		hasProDOS = readProDOSInfo(companion, (uint64_t) metadata->companion.st_size, proDOS);
		struct stat after;
		if (fstat(companion, &after) != 0 || !sameStamp(&metadata->companion, &after)) {
			close(companion);
			return 0;
		}
	}
	if (companion >= 0)
		close(companion);

	if (!codes && finderCodes(fd, finder))
		codes = finder;
	struct iigs_file_type type;
	enum iigs_type_source source = iigs_file_type(name, hasProDOS ? proDOS : NULL, codes, &type);
	// Finder information says only with the creator 'pdos' that a file is one of the Apple IIgs.
	if (source < IIGS_TYPE_FINDER || (source == IIGS_TYPE_FINDER && memcmp(codes + 4, "pdos", 4)) ||
			type.type > 0xff || type.aux > 0xffff)
		return 0;
	metadata->type = type.type;
	metadata->aux = (uint16_t) type.aux;
	return 1;
}

static DIR *directoryStream(int fd)
{
	// A separate open has a directory position of its own.
	int copy = openat(fd, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (copy < 0)
		return NULL;
	DIR *stream = fdopendir(copy);
	if (!stream)
		close(copy);
	return stream;
}

static void insertFile(struct IconDirectory *directory, const struct IconFile *candidate)
{
	size_t i = 0;
	while (i < directory->count && fileOrder(&directory->files[i], candidate) < 0)
		i++;
	if (i == kMaxIconFiles)
		return;
	if (directory->count < kMaxIconFiles)
		directory->count++;
	memmove(&directory->files[i + 1], &directory->files[i],
		(directory->count - i - 1) * sizeof(directory->files[0]));
	directory->files[i] = *candidate;
}

static const struct FileMetadata *knownMetadata(const struct IconDirectory *directory,
	const char *name, const struct stat *stamp)
{
	for (size_t i = 0; directory && i < directory->count; i++) {
		const struct IconFile *file = &directory->files[i];
		if (strcmp(file->name, name) == 0 && sameStamp(&file->stamp, stamp))
			return &file->metadata;
	}
	return NULL;
}

static int scanIconFiles(int fd, struct IconDirectory *directory, const struct IconDirectory *previous)
{
	DIR *stream = directoryStream(fd);
	if (!stream)
		return 0;

	struct dirent *entry;
	int complete;
	for (;;) {
		errno = 0;
		entry = readdir(stream);
		if (!entry) {
			complete = errno == 0;
			break;
		}
		const char *name = entry->d_name;
		struct stat stamp;
		if (strncmp(name, "._", 2) == 0 || strlen(name) > NAME_MAX ||
				fstatat(fd, name, &stamp, AT_SYMLINK_NOFOLLOW) != 0 ||
				!S_ISREG(stamp.st_mode) ||
				stamp.st_size <= 0 || stamp.st_size > kIIgsIconFileLimit)
			continue;

		int file = openat(fd, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
		if (file < 0)
			continue;
		struct IconFile candidate = {0};
		struct stat before;
		if (fstat(file, &before) == 0 && S_ISREG(before.st_mode) && sameStamp(&before, &stamp) &&
				fileMetadata(fd, name, file, NULL, knownMetadata(previous, name, &before), &candidate.metadata) &&
				candidate.metadata.type == kIIgsIconFileType &&
				fstat(file, &candidate.stamp) == 0 && sameStamp(&before, &candidate.stamp)) {
			strcpy(candidate.name, name);
			insertFile(directory, &candidate);
		}
		close(file);
	}
	closedir(stream);
	return complete;
}

#ifdef LS_IIGS_ICON_TEST
extern void LSIIgsTestIconRead(void);
#endif

// Recheck the opened file before caching, in case the directory changed during the scan.
static int loadIconFile(int directory, struct IconFile *file, int *valid)
{
	int fd = openat(directory, file->name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return 0;

	struct stat stamp;
	int complete = 0;
	if (fstat(fd, &stamp) == 0 && S_ISREG(stamp.st_mode) && sameStamp(&stamp, &file->stamp)) {
		size_t length = (size_t) stamp.st_size;
		file->bytes = malloc(length);
		if (file->bytes) {
			size_t at = 0;
			while (at < length) {
#ifdef LS_IIGS_ICON_TEST
				LSIIgsTestIconRead();
#endif
				ssize_t n = read(fd, file->bytes + at, length - at);
				if (n < 0 && errno == EINTR)
					continue;
				if (n <= 0)
					break;
				at += (size_t) n;
			}
			if (at == length && fstat(fd, &stamp) == 0 && sameStamp(&stamp, &file->stamp)) {
				int parsed = LSIIgsParseIconFile(file->bytes, length, &file->index);
				complete = parsed >= 0;
				*valid |= parsed > 0;
				if (!file->index.count) {
					free(file->bytes);
					file->bytes = NULL;
				}
			}
		}
	}
	close(fd);
	return complete;
}

static void freeDirectory(struct IconDirectory *directory)
{
	if (!directory)
		return;
	for (size_t i = 0; i < directory->count; i++) {
		free(directory->files[i].index.records);
		free(directory->files[i].bytes);
	}
	free(directory);
}

static int sameDirectory(const struct IconDirectory *a, const struct IconDirectory *b)
{
	if (!sameStamp(&a->stamp, &b->stamp) || a->count != b->count)
		return 0;
	for (size_t i = 0; i < a->count; i++) {
		if (strcmp(a->files[i].name, b->files[i].name) ||
				!sameStamp(&a->files[i].stamp, &b->files[i].stamp) ||
				!sameCompanion(&a->files[i].metadata, &b->files[i].metadata))
			return 0;
	}
	return 1;
}

// The caller holds the lock while using the record index and its backing bytes.
static struct IconDirectory *cachedDirectory(int fd)
{
	struct IconDirectory *directory = calloc(1, sizeof(*directory));
	if (!directory)
		return NULL;
	if (fstat(fd, &directory->stamp) != 0) {
		freeDirectory(directory);
		return NULL;
	}

	size_t slot = 0;
	while (slot < kMaxDirectories - 1 && cache[slot] && !sameNode(&cache[slot]->stamp, &directory->stamp))
		slot++;
	const struct IconDirectory *previous = cache[slot];
	if (previous && !sameNode(&previous->stamp, &directory->stamp))
		previous = NULL;
	struct stat after;
	if (!scanIconFiles(fd, directory, previous) || fstat(fd, &after) != 0 || !sameStamp(&directory->stamp, &after)) {
		freeDirectory(directory);
		return NULL;
	}

	if (cache[slot] && sameDirectory(cache[slot], directory)) {
		freeDirectory(directory);
		directory = cache[slot];
	} else {
		for (size_t i = 0; i < directory->count; i++) {
			if (!loadIconFile(fd, &directory->files[i], &directory->valid)) {
				freeDirectory(directory);
				return NULL;
			}
		}
		if (fstat(fd, &after) != 0 || !sameStamp(&directory->stamp, &after)) {
			freeDirectory(directory);
			return NULL;
		}
		freeDirectory(cache[slot]);
	}
	memmove(cache + 1, cache, slot * sizeof(cache[0]));
	cache[0] = directory;
	return directory;
}

static uint8_t *iconInDirectory(int fd, const char *name, uint16_t type, uint16_t aux, size_t *length, int *valid)
{
	pthread_mutex_lock(&cacheLock);
	const struct IconDirectory *directory = cachedDirectory(fd);
	const struct IIgsIconRecord *match = NULL, *fallback = NULL;
	if (directory && directory->valid) {
		*valid = 1;
		// GUESS: prefer visible Finder.Icons, then case variants. Sort by folded name and break ties by bytes.
		for (size_t i = 0; i < directory->count && !match; i++)
			match = LSIIgsMatchIcon(&directory->files[i].index, name, type, aux, &fallback);
	}
	if (!match)
		match = fallback;
	uint8_t *result = match ? LSIIgsMakeIconFamily(match, length) : NULL;
	pthread_mutex_unlock(&cacheLock);
	return result;
}

static int iconsNameOrder(const void *a, const void *b)
{
	return strcmp(a, b);
}

static uint8_t *iconInFolder(int parent, const char *folder, dev_t device, const char *name,
	uint16_t type, uint16_t aux, size_t *length, int *valid)
{
	int fd = openat(parent, folder, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
		return NULL;
	struct stat stamp;
	uint8_t *result = NULL;
	if (fstat(fd, &stamp) == 0 && stamp.st_dev == device)
		result = iconInDirectory(fd, name, type, aux, length, valid);
	close(fd);
	return result;
}

static uint8_t *iconAtLevel(int parent, dev_t device, const char *name,
	uint16_t type, uint16_t aux, size_t *length, int *valid)
{
	// A case-sensitive host can have several spellings. Prefer the usual one, then the capitals of ProDOS, which come first
	// in byte order too. Opening these two by name spares most lookups a walk through the entries of a large folder.
	static const char *const usual[] = {"Icons", "ICONS"};
	for (size_t i = 0; i < sizeof(usual) / sizeof(usual[0]); i++) {
		uint8_t *result = iconInFolder(parent, usual[i], device, name, type, aux, length, valid);
		if (*valid)
			return result;
	}

	DIR *stream = directoryStream(parent);
	if (!stream)
		return NULL;

	// Each of the five ASCII letters has two cases.
	char names[32][sizeof("Icons")];
	size_t count = 0;
	struct dirent *entry;
	while (count < sizeof(names) / sizeof(names[0]) && (entry = readdir(stream))) {
		if (LSIIgsNameOrder(entry->d_name, "Icons") == 0 &&
				strcmp(entry->d_name, usual[0]) != 0 && strcmp(entry->d_name, usual[1]) != 0)
			memcpy(names[count++], entry->d_name, sizeof("Icons"));
	}
	closedir(stream);
	qsort(names, count, sizeof(names[0]), iconsNameOrder);

	for (size_t i = 0; i < count; i++) {
		uint8_t *result = iconInFolder(parent, names[i], device, name, type, aux, length, valid);
		if (*valid)
			return result;
	}
	return NULL;
}

int _LSGetIIgsFileType(const char *path, int fd, uint16_t *type, uint16_t *aux)
{
	struct FileMetadata metadata = {0};
	if (!fileMetadata(AT_FDCWD, path, fd, NULL, NULL, &metadata))
		return 0;
	*type = metadata.type;
	*aux = metadata.aux;
	return 1;
}

uint8_t *_LSCopyIIgsIconData(const char *path, uint32_t macType, uint32_t creator, size_t *length)
{
	struct FileMetadata metadata = {0};
	uint8_t codes[IIGS_FINDER_TYPE_SIZE];
	for (size_t i = 0; i < 4; i++) {
		codes[i] = (uint8_t) (macType >> (24 - 8 * i));
		codes[4 + i] = (uint8_t) (creator >> (24 - 8 * i));
	}
	if (!fileMetadata(AT_FDCWD, path, -1, codes, NULL, &metadata))
		return NULL;

	struct stat target;
	if (stat(path, &target) != 0 || !S_ISREG(target.st_mode))
		return NULL;

	const char *slash = strrchr(path, '/');
	char directory[PATH_MAX];
	const char *start = ".";
	if (slash) {
		size_t size = slash == path ? 1 : (size_t) (slash - path);
		if (size >= sizeof(directory))
			return NULL;
		memcpy(directory, path, size);
		directory[size] = '\0';
		start = directory;
	}

	// A plain folder can be an IIgs volume in Darling. With no macOS counterpart,
	// use the nearest usable Icons directory within 16 levels on the same device. Only folders are compared:
	// on an overlay file system, which a Darling prefix is, a file can have another device number than its folder.
	int fd = open(start, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	uint8_t *result = NULL;
	struct stat here;
	dev_t device = fd >= 0 && fstat(fd, &here) == 0 ? here.st_dev : 0;
	for (int level = 0; fd >= 0 && level < kMaxParents; level++) {
		if (fstat(fd, &here) != 0 || here.st_dev != device)
			break;
		int valid = 0;
		result = iconAtLevel(fd, device, metadata.visible, metadata.type, metadata.aux, length, &valid);
		if (valid || level + 1 == kMaxParents)
			break;
		int above = openat(fd, "..", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		struct stat parent;
		if (above < 0)
			break;
		if (fstat(above, &parent) != 0 || parent.st_dev != device || sameNode(&here, &parent)) {
			close(above);
			break;
		}
		close(fd);
		fd = above;
	}
	if (fd >= 0)
		close(fd);
	return result;
}
