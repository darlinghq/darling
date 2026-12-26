/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 * QuickTime: import of sound files (AIFF, AIFF-C, WAVE) as movies.
 *
 * The Movie Toolbox opens files that are not movies with a movie import
 * component, which is found by the type of the file (Inside Macintosh:
 * QuickTime Components, "Movie Data Exchange Components"). AudioFile reads
 * the header of the sound file, and the track refers to its samples as they
 * are: uncompressed ones of 8 or 16 bits in one or two channels.
 *
 * Which files are imported, the formats and the errors were observed on
 * macOS 10.14.4 (i386, tier 2). Test: tests/src/quicktime_sound_import.c
 */

#include "qt_sound_import.h"
#include "qt_mov_writer.h"

#include <AudioToolbox/AudioToolbox.h>
#include <limits.h>
#include <string.h>
#include <strings.h>

/* Time scale of a new movie */
#define MOVIE_SCALE 600

OSType qt_sound_import_type(const FSRef *ref)
{
    static const struct {
        OSType file_type;
        const char *extension;
        OSType type;
    } types[] = {
        { 'AIFF', "aiff", kAudioFileAIFFType },
        { 'AIFC', "aifc", kAudioFileAIFCType },
        { 'WAVE', "wav", kAudioFileWAVEType },
        { 'AIFF', "aif", kAudioFileAIFFType },
    };
    const size_t count = sizeof(types) / sizeof(types[0]);
    FSCatalogInfo info;
    OSType file_type;
    UInt8 path[PATH_MAX];

    if (FSGetCatalogInfo(ref, kFSCatInfoFinderInfo, &info, NULL, NULL,
                         NULL) == noErr) {
        memcpy(&file_type, info.finderInfo, sizeof(file_type));
        for (size_t i = 0; i < count; i++)
            if (types[i].file_type == file_type)
                return types[i].type;
    }
    if (FSRefMakePath(ref, path, sizeof(path)) != noErr)
        return 0;

    const char *name = strrchr((const char *)path, '/');
    const char *dot = name ? strrchr(name, '.') : NULL;
    for (size_t i = 0; dot && i < count; i++)
        if (strcasecmp(dot + 1, types[i].extension) == 0)
            return types[i].type;
    return 0;
}

struct sound_file {
    const uint8_t *bytes;
    size_t size;
};

static OSStatus read_sound_file(void *client, SInt64 position,
                                UInt32 request, void *buffer, UInt32 *actual)
{
    const struct sound_file *file = client;

    *actual = 0;
    if (position < 0 || (UInt64)position >= file->size)
        return noErr;
    if (request > file->size - (size_t)position)
        request = (UInt32)(file->size - (size_t)position);
    memcpy(buffer, file->bytes + position, request);
    *actual = request;
    return noErr;
}

static SInt64 sound_file_size(void *client)
{
    return (SInt64)((const struct sound_file *)client)->size;
}

OSErr qt_sound_import(OSType type, const void *bytes, size_t size,
                      uint8_t **movie, size_t *movie_size)
{
    struct sound_file file = { bytes, size };
    AudioStreamBasicDescription format;
    AudioFileID audio;
    SInt64 offset = 0;
    UInt64 length = 0;
    UInt32 property;
    OSStatus status;

    *movie = NULL;
    *movie_size = 0;
    /* AIFF and AIFF-C stand for each other */
    status = AudioFileOpenWithCallbacks(&file, read_sound_file, NULL,
                                        sound_file_size, NULL, type, &audio);
    if (status != noErr)
        return badFileFormat;

    AudioFileTypeID found = 0;
    property = sizeof(found);
    status = AudioFileGetProperty(audio, kAudioFilePropertyFileFormat,
                                  &property, &found);
    if (status == noErr) {
        property = sizeof(format);
        status = AudioFileGetProperty(audio, kAudioFilePropertyDataFormat,
                                      &property, &format);
    }
    if (status == noErr) {
        property = sizeof(offset);
        status = AudioFileGetProperty(audio, kAudioFilePropertyDataOffset,
                                      &property, &offset);
    }
    if (status == noErr) {
        property = sizeof(length);
        status = AudioFileGetProperty(audio,
                                      kAudioFilePropertyAudioDataByteCount,
                                      &property, &length);
    }
    AudioFileClose(audio);
    if (status != noErr ||
        (found == kAudioFileWAVEType) != (type == kAudioFileWAVEType) ||
        offset < 0 || (UInt64)offset > size)
        return badFileFormat;

    if (format.mFormatID != kAudioFormatLinearPCM ||
        (format.mFormatFlags & kAudioFormatFlagIsFloat) ||
        (format.mBitsPerChannel != 8 && format.mBitsPerChannel != 16) ||
        (format.mChannelsPerFrame != 1 && format.mChannelsPerFrame != 2) ||
        format.mBytesPerFrame !=
            format.mChannelsPerFrame * format.mBitsPerChannel / 8 ||
        format.mSampleRate < 1 || format.mSampleRate >= 65536 ||
        format.mSampleRate != (uint32_t)format.mSampleRate)
        return unimpErr;

    /* A file that was cut off plays as far as it goes */
    if (length > size - (size_t)offset)
        length = size - (size_t)offset;

    struct qt_mov_write_track track = {
        .pcm = file.bytes + offset,
        .frames = (uint32_t)(length / format.mBytesPerFrame),
        .rate = (uint32_t)format.mSampleRate,
        .format = format.mBitsPerChannel == 8 ?
            (format.mFormatFlags & kAudioFormatFlagIsSignedInteger ?
             'twos' : 'raw ') :
            (format.mFormatFlags & kAudioFormatFlagIsBigEndian ?
             'twos' : 'sowt'),
        .channels = (uint16_t)format.mChannelsPerFrame,
        .bits = (uint16_t)format.mBitsPerChannel,
        .volume = 0x100,
    };
    if (!track.frames)
        return noErr;
    switch (qt_mov_write(&track, 1, MOVIE_SCALE, movie, movie_size)) {
    case QT_MOV_WRITE_OK:
        return noErr;
    case QT_MOV_WRITE_NO_MEMORY:
    case QT_MOV_WRITE_TOO_LARGE:
        return memFullErr;
    default:
        return unimpErr;
    }
}
