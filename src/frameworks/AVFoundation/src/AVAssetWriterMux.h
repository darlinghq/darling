/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef AVAssetWriterMux_h
#define AVAssetWriterMux_h

// Private to AVFoundation: the container writer behind AVAssetWriter.
//
// Files are written with the host libavformat (mov or mp4 muxer) through custom I/O over a guest file
// descriptor, so that every path the guest can create is writable, as for the demuxer in AVPlaybackEngine.h.
// Compressed samples go in as they are: video is length-prefixed (AVCC / HVCC) with its avcC / hvcC record as
// the codec extradata, audio is AAC with its AudioSpecificConfig.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AVAWMux AVAWMux;

typedef enum { AVAWMuxMP4, AVAWMuxMOV } AVAWMuxFormat;
typedef enum { AVAWMuxH264, AVAWMuxHEVC, AVAWMuxAAC } AVAWMuxCodec;

// NULL when the FFmpeg libraries are not available or the file cannot be created; errorOut (when not NULL)
// then holds a short description.
AVAWMux *AVAWMuxCreate(const char *path, AVAWMuxFormat format, char *errorOut, size_t errorSize);

// Returns the stream index, or -1. The extradata is copied.
int AVAWMuxAddVideo(AVAWMux *mux, AVAWMuxCodec codec, int width, int height, int timeScale,
                    const uint8_t *extradata, size_t extradataSize);
int AVAWMuxAddAudio(AVAWMux *mux, AVAWMuxCodec codec, int sampleRate, int channels,
                    const uint8_t *extradata, size_t extradataSize);

// Writes the header; no stream can be added after it.
bool AVAWMuxStart(AVAWMux *mux);
// pts, dts and duration are in the stream's time scale (the video time scale given to AVAWMuxAddVideo, the audio
// sample rate).
bool AVAWMuxWrite(AVAWMux *mux, int stream, const uint8_t *data, size_t size, int64_t pts, int64_t dts,
                  int64_t duration, bool keyFrame);
// Writes the trailer, closes the file and frees the writer, also when it fails.
bool AVAWMuxFinish(AVAWMux *mux);
// Closes the file without a trailer and frees the writer.
void AVAWMuxAbort(AVAWMux *mux);

#ifdef __cplusplus
}
#endif

#endif
