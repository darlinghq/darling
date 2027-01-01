/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

/*
 * Internal helpers for reading the audio properties published by a PipeWire
 * node. Kept free of libpipewire headers so the parsing can be unit-tested on
 * the host without a PipeWire server.
 */

#ifndef DARLING_PIPEWIRE_AUDIO_INFO_H_
#define DARLING_PIPEWIRE_AUDIO_INFO_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How long to wait for the session manager's default nodes after the server has
 * listed the nodes. Without an answer the first node stands for the default. */
#define DARLING_PW_DEFAULTS_WAIT_NS 500000000LL

/* PipeWire publishes channel positions either as "FL,FR" or as "[ FL FR ]".
 * Both forms describe the channels of the node when audio.channels is absent.
 * Returns 0 for an empty or unusable value. */
uint32_t darling_pw_channels_from_position(const char* position);

/* Reads audio.channels; falls back to the position list and then to two
 * channels, the same default a stereo CoreAudio device uses. */
uint32_t darling_pw_audio_channels(const char* channels, const char* position);

/* Reads audio.rate, falling back to the PipeWire clock's usual 48 kHz. */
uint32_t darling_pw_audio_rate(const char* rate);

/* Extracts the "name" member of a PipeWire default.* metadata value, which is
 * a JSON object such as { "name": "sink0" }. */
void darling_pw_default_name(const char* value, char* out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
