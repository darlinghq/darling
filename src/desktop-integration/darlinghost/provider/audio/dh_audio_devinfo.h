// SPDX-License-Identifier: GPL-3.0-only
// The provider's cache of the default output device. See dh_audio_devinfo.c.
#ifndef DH_AUDIO_DEVINFO_H
#define DH_AUDIO_DEVINFO_H
#include "darlinghost.h"
typedef dh_audio_device_info dh_devinfo; // generation counts the changes
int dh_devinfo_get(dh_devinfo *out);    // 1 and the values once the cache has been filled, else 0
void dh_devinfo_fill(void);             // fills it (CoreAudio, slow) and starts the listeners; not on the control queue
void dh_devinfo_set(uint32_t id, uint32_t flags, uint32_t rate, uint32_t period, uint32_t latency); // a probe result; a test's stand-in for a listener call
int dh_devinfo_test_buffer(uint32_t frames); // test only: the listener for the buffer size has to fire
#endif
