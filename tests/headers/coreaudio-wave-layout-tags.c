/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The WAVE channel layout tags of the macOS SDK (CoreAudioTypes/CoreAudioBaseTypes.h) are visible through the
// CoreAudio and AudioToolbox umbrella headers and have the SDK's values. Compile only.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>

#define CHECK(name, id, channels) _Static_assert(kAudioChannelLayoutTag_##name == ((id##U << 16) | channels), #name)

CHECK(WAVE_2_1, 133, 3);
CHECK(WAVE_3_0, 113, 3);
CHECK(WAVE_4_0_A, 132, 4);
CHECK(WAVE_4_0_B, 185, 4);
CHECK(WAVE_5_0_A, 117, 5);
CHECK(WAVE_5_0_B, 186, 5);
CHECK(WAVE_5_1_A, 121, 6);
CHECK(WAVE_5_1_B, 187, 6);
CHECK(WAVE_6_1, 188, 7);
CHECK(WAVE_7_1, 189, 8);
