// SPDX-License-Identifier: GPL-3.0-only
// What AudioHardware.cpp needs of the libdarlinghost backend when HAVE_DARLINGHOST_AUDIO is on. Hidden: the framework exports neither.
#pragma once
#include <memory>
#include <unordered_map>
#include "../AudioHardwareImpl.h"
#include "DHApi.h"

// Fills the map, once. Whether an ID is one of the backend's stream objects.
DH_HIDDEN void DHInitObjects(std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>>& objects);
DH_HIDDEN bool DHIsStreamObject(AudioObjectID objID);
