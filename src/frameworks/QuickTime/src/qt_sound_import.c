/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 * QuickTime: import of sound files (AIFF, AIFF-C, WAVE, MP3) as movies.
 *
 * The Movie Toolbox opens files that are not movies with a movie import
 * component, which is found by the type of the file (Inside Macintosh:
 * QuickTime Components, "Movie Data Exchange Components"). AudioFile reads
 * the header of the sound file, and the track refers to its samples as they
 * are: uncompressed ones of 8 or 16 bits in one or two channels. MP3 files
 * and AIFF-C files compressed with IMA4 or mu-law are decoded by ExtAudioFile
 * and the track holds 16-bit samples; on macOS it keeps the compressed
 * packets, so the sample description differs.
 *
 * Which files are imported, the formats and the errors were observed on
 * macOS 10.14.4 (i386, tier 2). Tests: tests/src/quicktime_sound_import.c,
 * tests/src/quicktime_compressed_import.c
 */

#include "qt_sound_import.h"
#include "qt_mov_writer.h"

#include <AudioToolbox/AudioToolbox.h>
#include <limits.h>
#include <stdlib.h>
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
        { 'MPG3', "mp3", kAudioFileMP3Type },
        { 'Mp3 ', "mp3", kAudioFileMP3Type },
        { 'MP3 ', "mp3", kAudioFileMP3Type },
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

static OSErr write_movie(const struct qt_mov_write_track *track,
                         uint8_t **movie, size_t *movie_size)
{
    if (!track->frames)
        return noErr;
    switch (qt_mov_write(track, 1, MOVIE_SCALE, movie, movie_size)) {
    case QT_MOV_WRITE_OK:
        return noErr;
    case QT_MOV_WRITE_NO_MEMORY:
    case QT_MOV_WRITE_TOO_LARGE:
        return memFullErr;
    default:
        return unimpErr;
    }
}

/* Decodes a compressed sound file to 16-bit samples in *pcm */
static OSStatus decode(AudioFileID audio, AudioStreamBasicDescription *format,
                       uint8_t **pcm, uint32_t *frames)
{
    ExtAudioFileRef reader;
    AudioStreamBasicDescription data;
    UInt32 property = sizeof(data);
    uint8_t *samples = NULL;
    size_t capacity = 0, count = 0;
    SInt64 expected = 0;
    OSStatus status;

    status = ExtAudioFileWrapAudioFileID(audio, false, &reader);
    if (status != noErr)
        return status;
    status = ExtAudioFileGetProperty(reader,
                                     kExtAudioFileProperty_FileDataFormat,
                                     &property, &data);
    if (status == noErr && (data.mChannelsPerFrame < 1 ||
                            data.mChannelsPerFrame > 2 ||
                            data.mSampleRate < 1 || data.mSampleRate >= 65536))
        status = badFileFormat;
    if (status == noErr) {
        memset(format, 0, sizeof(*format));
        format->mSampleRate = data.mSampleRate;
        format->mFormatID = kAudioFormatLinearPCM;
        format->mFormatFlags = kAudioFormatFlagIsSignedInteger |
                               kAudioFormatFlagIsPacked;
        format->mChannelsPerFrame = data.mChannelsPerFrame;
        format->mBitsPerChannel = 16;
        format->mFramesPerPacket = 1;
        format->mBytesPerFrame = format->mBytesPerPacket =
            2 * data.mChannelsPerFrame;
        status = ExtAudioFileSetProperty(
            reader, kExtAudioFileProperty_ClientDataFormat, sizeof(*format),
            format);
    }
    enum { CHUNK = 4096 };
    /* A whole song is large: ask for its length, so that the buffer is not
       grown by copying it */
    property = sizeof(expected);
    if (status == noErr &&
        ExtAudioFileGetProperty(reader,
                                kExtAudioFileProperty_FileLengthFrames,
                                &property, &expected) == noErr &&
        expected > 0 &&
        expected < UINT32_MAX / format->mBytesPerFrame - CHUNK) {
        capacity = (size_t)expected + CHUNK;
        samples = malloc(capacity * format->mBytesPerFrame);
        if (!samples)
            status = memFullErr;
    }
    while (status == noErr) {
        if (capacity - count < CHUNK) {
            capacity = capacity ? capacity * 2 : 16 * CHUNK;
            uint8_t *more = capacity > UINT32_MAX / format->mBytesPerFrame ?
                NULL : realloc(samples, capacity * format->mBytesPerFrame);
            if (!more) {
                status = memFullErr;
                break;
            }
            samples = more;
        }
        AudioBufferList list = {
            .mNumberBuffers = 1,
            .mBuffers[0] = { format->mChannelsPerFrame,
                             CHUNK * format->mBytesPerFrame,
                             samples + count * format->mBytesPerFrame },
        };
        UInt32 read = CHUNK;
        status = ExtAudioFileRead(reader, &read, &list);
        if (status != noErr || !read)
            break;
        count += read;
    }
    ExtAudioFileDispose(reader);
    if (status != noErr) {
        free(samples);
        return status;
    }
    *pcm = samples;
    *frames = (uint32_t)count;
    return noErr;
}

static OSErr import_compressed(AudioFileID audio, uint8_t **movie,
                               size_t *movie_size)
{
    AudioStreamBasicDescription format;
    uint8_t *pcm = NULL;
    uint32_t frames = 0;
    OSStatus status = decode(audio, &format, &pcm, &frames);

    if (status == memFullErr)
        return memFullErr;
    if (status != noErr || !frames) {
        free(pcm);
        return noMovieFound;
    }
    struct qt_mov_write_track track = {
        .pcm = pcm,
        .frames = frames,
        .rate = (uint32_t)format.mSampleRate,
        .format = 'sowt',
        .channels = (uint16_t)format.mChannelsPerFrame,
        .bits = 16,
        .volume = 0x100,
    };
    OSErr error = write_movie(&track, movie, movie_size);
    free(pcm);
    return error;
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
        return type == kAudioFileMP3Type ? noMovieFound : badFileFormat;
    if (type == kAudioFileMP3Type) {
        OSErr error = import_compressed(audio, movie, movie_size);
        AudioFileClose(audio);
        return error;
    }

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

    /* an AIFF-C file under the extension of an AIFF one is one too */
    if (type != kAudioFileWAVEType &&
        (format.mFormatID == kAudioFormatAppleIMA4 ||
         format.mFormatID == kAudioFormatULaw)) {
        /* A file that was cut off plays as far as its whole packets go. What
           follows the packets of a complete file is never more than what is
           cut here */
        size_t packet = (format.mFormatID == kAudioFormatAppleIMA4 ? 34 : 1) *
                        format.mChannelsPerFrame;
        if (packet)
            file.size -= (size - (size_t)offset) % packet;
        status = AudioFileOpenWithCallbacks(&file, read_sound_file, NULL,
                                            sound_file_size, NULL, type,
                                            &audio);
        if (status != noErr)
            return badFileFormat;
        OSErr error = import_compressed(audio, movie, movie_size);
        AudioFileClose(audio);
        return error;
    }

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
    return write_movie(&track, movie, movie_size);
}
