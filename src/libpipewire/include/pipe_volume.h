/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

/*
 * Volume and mute of the default audio output or input node of the PipeWire
 * server, read from and written to the node's Props (channelVolumes, mute).
 * Like pipe_client.h this exposes no libpipewire or libspa types.
 */

#ifndef DARLING_PIPEWIRE_VOLUME_H_
#define DARLING_PIPEWIRE_VOLUME_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct darling_pw_volume;

/* output != 0 follows the default Audio/Sink node, otherwise the default
 * Audio/Source node. Returns 0, or a negative errno when no server can be
 * reached. */
int darling_pw_volume_open(int output, struct darling_pw_volume** out);
/* Like the above, but follows one node id rather than the server's default
 * sink/source. input selects the media class used while the node is not yet
 * bound. Used by HAL devices for a specific PipeWire sink or source. */
int darling_pw_volume_open_node(uint32_t node_id, int input,
	struct darling_pw_volume** out);
void darling_pw_volume_close(struct darling_pw_volume* volume);

/* Waits until the server has reported a volume or mute value that differs from the one last seen, for any of the open clients,
 * and returns the number of such reports so far. Returns at once if that is not `seen`, the result of the last call (0 at
 * first). No callback is made: a thread of the caller waits, so that no macOS code runs on a thread of PipeWire's. */
uint32_t darling_pw_volume_wait(uint32_t seen);

/* Linear gain (the mean of the channel volumes) and mute of the followed node,
 * as last published by the server. Returns -ENODEV while no node is known and
 * -EPIPE once the connection has ended (it is not made again: close the client). */
int darling_pw_volume_get(struct darling_pw_volume* volume, float* linear, int* mute);
int darling_pw_volume_set_linear(struct darling_pw_volume* volume, float linear);
int darling_pw_volume_set_mute(struct darling_pw_volume* volume, int mute);

#ifdef __cplusplus
}
#endif

#endif
