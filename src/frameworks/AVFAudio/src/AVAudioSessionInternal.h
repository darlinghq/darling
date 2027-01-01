// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DARLING_AVAUDIOSESSION_INTERNAL_H
#define DARLING_AVAUDIOSESSION_INTERNAL_H

#import <Foundation/Foundation.h>
#import <CoreAudio/AudioHardware.h>

__attribute__((visibility("hidden"))) AudioObjectID DarlingAudioSessionDefaultDevice(BOOL input);

#endif
