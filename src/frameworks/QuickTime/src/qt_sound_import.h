/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 * QuickTime: import of sound files (AIFF, AIFF-C, WAVE) as movies.
 * This is not the public Apple QuickTime ABI.
 */
#ifndef QT_SOUND_IMPORT_H
#define QT_SOUND_IMPORT_H

#include <CoreServices/CoreServices.h>
#include <stddef.h>
#include <stdint.h>

/* The AudioFile type of the sound file at ref, by its file type or else its
 * file name extension; 0 for a file that is not imported as sound. */
__attribute__((visibility("hidden")))
OSType qt_sound_import_type(const FSRef *ref);

/* Make the image of a movie file with one sound track out of a sound file
 * in memory. *movie is freed by the caller; it is NULL, with noErr, for a
 * file without samples. */
__attribute__((visibility("hidden")))
OSErr qt_sound_import(OSType type, const void *file, size_t size,
                      uint8_t **movie, size_t *movie_size);

#endif
