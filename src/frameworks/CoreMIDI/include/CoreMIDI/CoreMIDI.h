/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#ifndef _CoreMIDI_H_
#define _CoreMIDI_H_

#import <Foundation/Foundation.h>

#import <CoreMIDI/MIDIServices.h>
#import <CoreMIDI/MIDISetup.h>
#import <CoreMIDI/MIDIThruConnection.h>
#import <CoreMIDI/MIDICIProfile.h>
#import <CoreMIDI/MIDICIProfileState.h>
#import <CoreMIDI/MIDICISession.h>
#import <CoreMIDI/BLEMIDIAccessor.h>
#import <CoreMIDI/MIDINetworkSession.h>
#import <CoreMIDI/MIDINetworkHost.h>
#import <CoreMIDI/MIDINetworkConnection.h>

void* MIDIConfigCheckVirginState(void);
void* MIDIConfigDelete(void);
void* MIDIConfigDuplicate(void);
void* MIDIConfigExists(void);
void* MIDIConfigGetCurrent(void);
void* MIDIConfigGetList(void);
void* MIDIConfigInstall(void);
void* MIDIConfigNew(void);
void* MIDIConfigRename(void);
void* MIDIDeviceDBGetManufModelProperties(void);
void* MIDIDeviceDBGetManufacturers(void);
void* MIDIDeviceDBGetModels(void);
void* MIDIGet32BitOnlyDrivers(void);
void* MIDIServerIs32Bit(void);
void* MIDIServerRun(void);
void* MIDISetNotificationRunLoop(void);
void* MIDITimerTaskCreate(void);
void* MIDITimerTaskDispose(void);
void* MIDITimerTaskSetNextWakeTime(void);

#endif
