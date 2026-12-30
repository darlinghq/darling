/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_app_files.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_bridge.h"
#include "cfm_toolbox.h"

/* Files.h: an FSRef is 80 bytes and an FSCatalogInfo 144; with kFSCatInfoVolume and kFSCatInfoFinderInfo asked for, the volume reference
   number is at offset 2 and the Finder information, as the bytes on disk (big-endian), at offset 72, its first four the file type */
enum { FSREF_SIZE = 80, CATINFO_SIZE = 144, CATINFO_VOLUME = 0x4, CATINFO_FINDER_INFO = 0x800, VOLUME_AT = 2, FINDER_INFO_AT = 72 };
enum { NAME_MAX_BYTES = 31, RECORD_HEAD = 8 };  /* a record: vRefNum, fType, versNum, then the name */

static struct cfm_app_files current;
static uint8_t cleared[CFM_APP_FILES_MAX];  /* the documents ClrAppFiles was called on */

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

static void put32(uint8_t *p, uint32_t v)
{
	put16(p, (uint16_t)(v >> 16));
	put16(p + 2, (uint16_t)v);
}

/* The base name of path and its length, cut at the 31 bytes of a file name */
static size_t base_name(const char *path, const char **name)
{
	const char *slash = strrchr(path, '/');
	size_t n;

	*name = slash != NULL ? slash + 1 : path;
	n = strlen(*name);
	return n > NAME_MAX_BYTES ? NAME_MAX_BYTES : n;
}

/* The bytes of the record of the document i: its length is the head and the name's length byte and bytes, rounded up to even */
static uint32_t record_size(unsigned i)
{
	const char *name;

	return RECORD_HEAD + ((1u + (uint32_t)base_name(current.file[i].path, &name) + 1u) & ~1u);
}

int cfm_app_files_resolve(const struct cfm_host *host, const char *const *paths, unsigned count, char *msg, size_t msglen)
{
	int32_t (*make_ref)(const char *, void *, void *);
	int16_t (*catalog_info)(const void *, uint32_t, void *, void *, void *, void *);
	unsigned i;

	memset(&current, 0, sizeof current);
	memset(cleared, 0, sizeof cleared);
	if (count == 0)
		return 1;
	if (count > CFM_APP_FILES_MAX) {
		snprintf(msg, msglen, "%u documents are more than the %u a program is given", count, CFM_APP_FILES_MAX);
		return 0;
	}
	make_ref = host->find_routine != NULL ? (int32_t (*)(const char *, void *, void *))host->find_routine(host->ctx, "FSPathMakeRef") : NULL;
	catalog_info = host->find_routine != NULL
		? (int16_t (*)(const void *, uint32_t, void *, void *, void *, void *))host->find_routine(host->ctx, "FSGetCatalogInfo") : NULL;
	if (make_ref == NULL || catalog_info == NULL) {
		snprintf(msg, msglen, "there is no File Manager to look the documents up in");
		return 0;
	}
	for (i = 0; i < count; i++) {
		char absolute[PATH_MAX];
		uint8_t ref[FSREF_SIZE], info[CATINFO_SIZE];
		struct cfm_app_file *f = &current.file[i];

		if (realpath(paths[i], absolute) == NULL
			|| make_ref(absolute, ref, NULL) != 0
			|| catalog_info(ref, CATINFO_VOLUME | CATINFO_FINDER_INFO, info, NULL, NULL, NULL) != 0) {
			snprintf(msg, msglen, "cannot open the document %s: it cannot be found", paths[i]);
			memset(&current, 0, sizeof current);
			return 0;
		}
		f->path = paths[i];
		memcpy(&f->vref, info + VOLUME_AT, sizeof f->vref);
		f->type = (uint32_t)info[FINDER_INFO_AT] << 24 | (uint32_t)info[FINDER_INFO_AT + 1] << 16
			| (uint32_t)info[FINDER_INFO_AT + 2] << 8 | info[FINDER_INFO_AT + 3];
	}
	current.count = count;
	return 1;
}

const struct cfm_app_files *cfm_app_files_current(void)
{
	return &current;
}

uint32_t cfm_app_files_block_size(void)
{
	uint32_t size = 4;
	unsigned i;

	for (i = 0; i < current.count; i++)
		size += record_size(i);
	return size;
}

void cfm_app_files_fill(uint8_t *block)
{
	uint32_t at = 4;
	unsigned i;

	put16(block, 0);  /* the message appOpen */
	put16(block + 2, (uint16_t)current.count);
	for (i = 0; i < current.count; i++) {
		const char *name;
		size_t n = base_name(current.file[i].path, &name);

		put16(block + at, (uint16_t)current.file[i].vref);
		put32(block + at + 2, cleared[i] ? 0 : current.file[i].type);
		put16(block + at + 6, 0);  /* versNum is 0, the only value Inside Macintosh gives it */
		block[at + RECORD_HEAD] = (uint8_t)n;
		memcpy(block + at + RECORD_HEAD + 1, name, n);
		if ((n + 1) & 1u)
			block[at + RECORD_HEAD + 1 + n] = 0;  /* the padding byte */
		at += record_size(i);
	}
}

static uint8_t *guest_bytes(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;
}

/* CountAppFiles(VAR message, VAR count): appOpen (0) and the number of documents the program was opened with */
CFM_TOOLBOX_ROUTINE(cfm_tb_count_app_files)
{
	uint8_t *message = guest_bytes(env, args[0], 2), *count = guest_bytes(env, args[1], 2);

	(void)result;
	if (message != NULL)
		put16(message, 0);
	if (count != NULL)
		put16(count, (uint16_t)current.count);
	return NULL;
}

/* GetAppFiles(index, VAR theFile): the AppFile record of the document index (1 is the first); an index that names none leaves theFile as it was */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_app_files)
{
	unsigned index = (uint16_t)args[0];
	uint8_t *block, *out;
	uint32_t at = 4, length;
	unsigned i;

	(void)result;
	if (index < 1 || index > current.count)
		return NULL;
	if ((block = malloc(cfm_app_files_block_size())) == NULL)
		return "GetAppFiles: out of memory";
	cfm_app_files_fill(block);
	for (i = 1; i < index; i++)
		at += record_size(i - 1);
	length = RECORD_HEAD + 1u + block[at + RECORD_HEAD];
	if ((out = guest_bytes(env, args[1], length)) != NULL)
		memcpy(out, block + at, length);
	free(block);
	return NULL;
}

/* ClrAppFiles(index): the file type of the document index becomes 0, which is how a program says that it has dealt with it */
CFM_TOOLBOX_ROUTINE(cfm_tb_clr_app_files)
{
	unsigned index = (uint16_t)args[0];

	(void)env; (void)result;
	if (index >= 1 && index <= current.count)
		cleared[index - 1] = 1;
	return NULL;
}
