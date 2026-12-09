/* SPDX-License-Identifier: GPL-3.0-only */
/* Files for the host tests of LaunchCFMApp's file and main: a temporary directory, files written into it and removed at the
   end, and a MacBinary wrapper. Plain C, in the style of cfm_test.h (one test program per file). */
#ifndef CFM_TMP_H
#define CFM_TMP_H

#include <stdlib.h>
#include <unistd.h>

enum { TMP_FILES_MAX = 32, TMP_PATH = 300, MACBINARY_HEADER = 128, MACBINARY_TRAILER = 100 };

static char tmp_dir[256], tmp_created[TMP_FILES_MAX][TMP_PATH];
static unsigned tmp_count;

static inline void tmp_init(const char *prefix)
{
	const char *tmp = getenv("TMPDIR");

	snprintf(tmp_dir, sizeof tmp_dir, "%s/%s_XXXXXX", tmp != NULL && *tmp != 0 ? tmp : "/tmp", prefix);
	if (mkdtemp(tmp_dir) == NULL) {
		printf("cannot make a directory\n");
		exit(2);
	}
}

/* Remembers a path for tmp_cleanup, which removes the files and the directory */
static inline void tmp_remember(const char *path)
{
	if (tmp_count == TMP_FILES_MAX) {
		printf("too many files\n");
		exit(2);
	}
	snprintf(tmp_created[tmp_count++], TMP_PATH, "%s", path);
}

static inline void tmp_cleanup(void)
{
	unsigned i;

	for (i = 0; i < tmp_count; i++)
		unlink(tmp_created[i]);
	rmdir(tmp_dir);
}

/* A file of the given bytes in the directory; its path in out */
static inline void tmp_write(const char *name, const uint8_t *bytes, size_t len, char out[TMP_PATH])
{
	FILE *f;

	snprintf(out, TMP_PATH, "%s/%s", tmp_dir, name);
	tmp_remember(out);
	f = fopen(out, "wb");
	if (f == NULL || (len != 0 && fwrite(bytes, 1, len, f) != len) || fclose(f) != 0) {
		printf("cannot write %s\n", out);
		exit(2);
	}
}

/* A MacBinary file: a header for a data fork of len bytes, the fork, and MACBINARY_TRAILER bytes after it that are
   not part of it. out has room for all of that. Returns its length. */
static inline size_t tmp_macbinary(uint8_t *out, const uint8_t *fork, size_t len)
{
	memset(out, 0, MACBINARY_HEADER);
	out[1] = 5; memcpy(out + 2, "hello", 5);
	out[83] = (uint8_t)(len >> 24); out[84] = (uint8_t)(len >> 16); out[85] = (uint8_t)(len >> 8); out[86] = (uint8_t)len;
	memcpy(out + MACBINARY_HEADER, fork, len);
	memset(out + MACBINARY_HEADER + len, 0xEE, MACBINARY_TRAILER);
	return MACBINARY_HEADER + len + MACBINARY_TRAILER;
}

/* A MacBinary file of a data fork and a resource fork (MacBinary II Standard: the lengths are the words at 83 and 87, and the
   data fork is padded to a multiple of 128 bytes), and MACBINARY_TRAILER bytes after the resource fork. The bytes between the
   forks are 0xEE. Returns its length; out has room for all of it. */
static inline size_t tmp_macbinary_forked(uint8_t *out, const uint8_t *data, size_t data_len, const uint8_t *rsrc, size_t rsrc_len)
{
	size_t padded = (data_len + 127) & ~(size_t)127;

	memset(out, 0xEE, MACBINARY_HEADER + padded + rsrc_len + MACBINARY_TRAILER);
	memset(out, 0, MACBINARY_HEADER);
	out[1] = 5; memcpy(out + 2, "hello", 5);
	out[83] = (uint8_t)(data_len >> 24); out[84] = (uint8_t)(data_len >> 16); out[85] = (uint8_t)(data_len >> 8); out[86] = (uint8_t)data_len;
	out[87] = (uint8_t)(rsrc_len >> 24); out[88] = (uint8_t)(rsrc_len >> 16); out[89] = (uint8_t)(rsrc_len >> 8); out[90] = (uint8_t)rsrc_len;
	memcpy(out + MACBINARY_HEADER, data, data_len);
	memcpy(out + MACBINARY_HEADER + padded, rsrc, rsrc_len);
	return MACBINARY_HEADER + padded + rsrc_len + MACBINARY_TRAILER;
}

#endif
