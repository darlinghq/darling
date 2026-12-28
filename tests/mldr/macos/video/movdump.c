/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest V0 video demux: sample table and edit-applied timeline of a .mov through upstream qt_mov_probe.c. */

#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "qt_mov_probe.h"

#define VIDE 0x76696465u
#define MAX_TRACKS 32
#define MAX_EDITS 256

static void die(const char *msg)
{
	fprintf(stderr, "movdump: %s\n", msg);
	exit(1);
}

static uint64_t mulu(uint64_t a, uint64_t b)
{
	uint64_t r;
	if (__builtin_mul_overflow(a, b, &r))
		die("time arithmetic overflow");
	return r;
}

static uint64_t addu(uint64_t a, uint64_t b)
{
	uint64_t r;
	if (__builtin_add_overflow(a, b, &r))
		die("time arithmetic overflow");
	return r;
}

static int streq(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return *a == *b;
}

static uint64_t gcd64(uint64_t a, uint64_t b)
{
	while (b) {
		uint64_t t = a % b;
		a = b;
		b = t;
	}
	return a;
}

static void print_rat(uint64_t n, uint64_t d)
{
	uint64_t g = gcd64(n, d);
	printf("%llu/%llu", (unsigned long long)(n / g), (unsigned long long)(d / g));
}

static uint64_t fnv1a(const uint8_t *p, size_t n)
{
	uint64_t h = 0xcbf29ce484222325ULL;
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

static void print_hash(const uint8_t *file, size_t flen, const struct qt_mov_sample *s)
{
	if (s->offset > flen || s->size > flen - s->offset)
		die("sample outside the file");
	printf(" %016llx\n", (unsigned long long)fnv1a(file + s->offset, s->size));
}

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint32_t be16(const uint8_t *p)
{
	return (uint32_t)p[0] << 8 | p[1];
}

static void print_entry(const struct qt_mov_samples *sm)
{
	if (sm->description_length < 36)
		die("short sample description");
	const uint8_t *d = sm->description;
	uint32_t f = be32(d + 4);
	printf("%c%c%c%c %u %u\n", (int)(f >> 24), (int)(f >> 16 & 255), (int)(f >> 8 & 255), (int)(f & 255),
	    be16(d + 32), be16(d + 34));
}

static uint64_t sample_duration(const struct qt_mov_samples *sm, uint64_t media_duration, size_t i)
{
	uint64_t end = i + 1 < sm->count ? sm->items[i + 1].time : media_duration;
	if (end < sm->items[i].time)
		die("sample past the media duration");
	return end - sm->items[i].time;
}

static void print_table(const uint8_t *file, size_t len, const struct qt_mov_samples *sm,
    const struct qt_mov_track_info *tr)
{
	for (size_t i = 0; i < sm->count; i++) {
		printf("%zu %llu %u ", i, (unsigned long long)sm->items[i].offset, sm->items[i].size);
		print_rat(sm->items[i].time, tr->media_time_scale);
		printf(" ");
		print_rat(sample_duration(sm, tr->media_duration, i), tr->media_time_scale);
		print_hash(file, len, &sm->items[i]);
	}
}

static void print_timeline(const uint8_t *file, size_t len, size_t ti, const struct qt_mov_samples *sm,
    const struct qt_mov_track_info *tr, const struct qt_mov_header *hdr)
{
	struct qt_mov_edit_entry *ed = calloc(MAX_EDITS, sizeof *ed);
	size_t ned = 0;
	if (!ed)
		die("out of memory");
	if (tr->edit_list == QT_MOV_EDITS_PRESENT) {
		if (qt_mov_track_edits(file, len, ti, ed, MAX_EDITS, &ned))
			die("cannot read the edit list");
	} else if (tr->edit_list == QT_MOV_EDITS_NONE) {
		uint64_t d = mulu(tr->media_duration, hdr->timescale);
		if (d % tr->media_time_scale || d / tr->media_time_scale > UINT32_MAX)
			die("media duration not representable in movie time");
		ed[0].duration = (uint32_t)(d / tr->media_time_scale);
		ed[0].media_time = 0;
		ed[0].rate = 0x10000;
		ned = 1;
	} else {
		die("unsupported edit list");
	}
	uint64_t mvts = hdr->timescale, mts = tr->media_time_scale, movie_t = 0;
	size_t out = 0;
	for (size_t e = 0; e < ned; e++) {
		if (ed[e].media_time < -1)
			die("invalid media_time");
		if (ed[e].media_time == -1) {
			movie_t = addu(movie_t, ed[e].duration);
			continue;
		}
		if (ed[e].rate != 0x10000)
			die("unsupported edit rate");
		uint64_t mt = (uint64_t)ed[e].media_time;
		for (size_t i = 0; i < sm->count; i++) {
			uint64_t t = sm->items[i].time;
			uint64_t delta = 0;
			if (t < mt) {
				if (addu(t, sample_duration(sm, tr->media_duration, i)) <= mt)
					continue;
			} else {
				delta = t - mt;
			}
			if (mulu(delta, mvts) >= mulu(ed[e].duration, mts))
				continue;
			printf("%zu %zu ", out++, i);
			print_rat(addu(mulu(movie_t, mts), mulu(delta, mvts)), mulu(mvts, mts));
			print_hash(file, len, &sm->items[i]);
		}
		movie_t = addu(movie_t, ed[e].duration);
	}
	free(ed);
}

int main(int argc, char **argv)
{
	if (argc != 3)
		die("usage: movdump table|timeline|head <clip>");
	int timeline = streq(argv[1], "timeline");
	int head = streq(argv[1], "head"); // the hash of the first page of the mapping, for the harness's mapping check
	if (!timeline && !head && !streq(argv[1], "table"))
		die("unknown mode");

	int fd = open(argv[2], O_RDONLY);
	if (fd < 0)
		die("cannot open the clip");
	struct stat st;
	if (fstat(fd, &st) || st.st_size <= 0)
		die("cannot stat the clip");
	size_t len = (size_t)st.st_size;
	const uint8_t *file = mmap(0, len, PROT_READ, MAP_PRIVATE, fd, 0);
	if (file == MAP_FAILED)
		die("cannot map the clip");
	close(fd);
	if (head) {
		printf("%016llx\n", (unsigned long long)fnv1a(file, len < 4096 ? len : 4096));
		exit(0);
	}

	struct qt_mov_header hdr;
	if (qt_mov_probe(file, len, &hdr))
		die("no movie header");
	struct qt_mov_track_info *tracks = calloc(MAX_TRACKS, sizeof *tracks);
	size_t ntracks = 0;
	if (!tracks || qt_mov_list_tracks(file, len, tracks, MAX_TRACKS, &ntracks))
		die("cannot list tracks");
	size_t ti = 0;
	while (ti < ntracks && tracks[ti].handler != VIDE)
		ti++;
	if (ti == ntracks || !tracks[ti].has_media)
		die("no video track");

	struct qt_mov_samples sm;
	if (qt_mov_track_samples(file, len, ti, &sm) || !sm.count)
		die("cannot read the sample table");

	if (timeline)
		print_timeline(file, len, ti, &sm, &tracks[ti], &hdr);
	else
		print_table(file, len, &sm, &tracks[ti]);
	print_entry(&sm);
	free(sm.items);
	free(tracks);
	munmap((void *)file, len);
	exit(0); // the FEX entry has no crt to call exit when main returns, and stdout is flushed there
}
