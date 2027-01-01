/* SPDX-License-Identifier: GPL-3.0-or-later
 * QuickTime: private serializer for single-fork PCM movie files.
 * This is not the public Apple QuickTime ABI.
 */
#ifndef QT_MOV_WRITER_H
#define QT_MOV_WRITER_H

#include <stddef.h>
#include <stdint.h>

/* Largest movie image: the bound of the PCM reader. A compressed sound file is
 * decoded into one, and a song of ten minutes takes about 110 MB. */
#define QT_MOV_WRITE_MAX_BYTES (256u * 1024u * 1024u)

/* Largest edit list of a track. */
#define QT_MOV_WRITE_MAX_EDITS 65536u

/* Edit list entry (QTFF, Edit List Atoms, version 0). */
struct qt_mov_write_edit {
    uint32_t duration;   /* movie time units, > 0 */
    int32_t media_time;  /* media time units, -1 for an empty edit */
    int32_t rate;        /* 16.16; only 0x10000 is written */
};

struct qt_mov_write_track {
    const void *pcm;   /* frames * channels * sample width, in the representation of format */
    uint32_t frames;   /* media samples, one media time unit each */
    uint32_t rate;     /* media time scale and integer sample rate, 1..65535 */
    uint32_t format;   /* 'raw ' (unsigned 8-bit), 'twos' or 'sowt' */
    uint16_t channels; /* 1 or 2 */
    uint16_t volume;   /* track volume, 8.8 fixed point */
    /* Without edits the track maps its whole media from time zero at normal
     * rate and no edit list is written. */
    const struct qt_mov_write_edit *edits;
    uint32_t edit_count;
    uint16_t bits;     /* of a sample, 8 or 16; 0: 8 for 'raw ', else 16 */
};

enum qt_mov_write_status {
    QT_MOV_WRITE_OK = 0,
    QT_MOV_WRITE_INVALID_ARGUMENT = -1,
    QT_MOV_WRITE_UNSUPPORTED = -2, /* outside the supported subset */
    QT_MOV_WRITE_TOO_LARGE = -3,
    QT_MOV_WRITE_NO_MEMORY = -4
};

/* Serialize a complete single-fork movie: a file type atom, one movie data
 * atom with the samples of each track in track order, then the movie atom.
 * A track without edits maps its whole media from time zero at normal rate
 * and lasts frames * movie_scale / rate movie time units, rounded down,
 * which must not be zero. A track with edits gets an edit list and lasts
 * the sum of their durations; each media edit must stay within the media,
 * and the last edit must not be empty. Each track has one version 0 sound
 * description, one chunk and a constant sample size; its samples are
 * written once, however often the edits refer to them. On success *out is
 * a malloc'd buffer that the caller frees; the outputs are unchanged on
 * failure. */
__attribute__((visibility("hidden")))
int qt_mov_write(const struct qt_mov_write_track *tracks, size_t count,
                 int32_t movie_scale, uint8_t **out, size_t *length);

#endif
