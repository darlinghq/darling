/*
 * Stand-in for <xar/xar.h>, for tests/xip-extract-cpio.py: the archive named to
 * xar_open() is the unpacked "Content" member itself.
 *
 * This file is part of Darling and is free software under the GNU General Public
 * License, version 3 or later.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define READ 0
enum { XAR_STREAM_ERR = -1, XAR_STREAM_OK, XAR_STREAM_END };

typedef FILE *xar_t;
typedef FILE *xar_file_t;
typedef int *xar_iter_t;

typedef struct {
	char *next_out;
	unsigned int avail_out;
	unsigned long long total_out;
	FILE *content;
} xar_stream;

static inline xar_t xar_open(const char *path, int mode) { return fopen(path, "rb"); }
static inline xar_iter_t xar_iter_new(void) { static int iter; return &iter; }
static inline void xar_iter_free(xar_iter_t i) {}
static inline xar_file_t xar_file_first(xar_t x, xar_iter_t i) { return x; }
static inline xar_file_t xar_file_next(xar_iter_t i) { return NULL; }
static inline char *xar_get_path(xar_file_t f) { return strdup("Content"); }
static inline int xar_verify(xar_t x, xar_file_t f) { return XAR_STREAM_OK; }

/* The declared size of the member: that of the file, unless the test says otherwise.
 * An empty XAR_STUB_SIZE stands for <size/>, which has no value. */
static inline int xar_prop_get(xar_file_t f, const char *key, const char **value)
{
	static char size[32];
	const char *declared = getenv("XAR_STUB_SIZE");

	if (strcmp(key, "data/size") != 0)
		return -1;
	fseek(f, 0, SEEK_END);
	snprintf(size, sizeof(size), "%ld", ftell(f));
	*value = !declared ? size : *declared ? declared : NULL;
	return 0;
}

static inline int xar_extract_tostream_init(xar_t x, xar_file_t f, xar_stream *stream)
{
	stream->content = f;
	stream->total_out = 0;
	return XAR_STREAM_OK;
}

/* As in libxar: a call may deliver less than asked, and the end is reported
 * only by a call made after all the data was delivered. */
static inline int xar_extract_tostream(xar_stream *stream)
{
	static long calls;
	const char *limit = getenv("XAR_STUB_CALL_LIMIT");

	if (limit && ++calls > atol(limit))
		return XAR_STREAM_ERR;
	size_t want = stream->avail_out < 1000 ? stream->avail_out : 1000;
	size_t got = fread(stream->next_out, 1, want, stream->content);

	stream->next_out += got;
	stream->avail_out -= got;
	stream->total_out += got;
	return got ? XAR_STREAM_OK : XAR_STREAM_END;
}

static inline void xar_extract_tostream_end(xar_stream *stream) {}
static inline void xar_close(xar_t x) { fclose(x); }
