// SPDX-License-Identifier: GPL-3.0-only
// dh_client_audio: the audio channel's client side (dh_audio_* of darlinghost.h) and the one hidden call the tests add. Internal.
#ifndef DH_CLIENT_AUDIO_H
#define DH_CLIENT_AUDIO_H
#include "dh_client_call.h"
#include "darlinghost.h"

// dh_audio_open with the open request's private flags (dh_audio_proto.h: DHA_X_*). Only tests pass any: the provider refuses them
// unless it is a --test provider and the connection passed DH_TEST.
DH_HIDDEN int32_t dh_audio_open_ex(uint32_t conn, dh_audio_desc *d, uint32_t xflags, uint32_t *ch);
#endif
