// SPDX-License-Identifier: GPL-3.0-only
// A placeholder so that the framework links with the switch on while the backend is not there yet: no device at all. The commit that
// brings the objects of the backend removes this file.
#include <memory>
#include <unordered_map>
#include "../AudioHardwareImpl.h"

void DHInitObjects(std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>>&) {}
bool DHIsStreamObject(AudioObjectID) { return false; }
