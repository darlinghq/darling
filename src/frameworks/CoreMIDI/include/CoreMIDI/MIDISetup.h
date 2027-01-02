/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#ifndef __MIDISetup_h__
#define __MIDISetup_h__

#include <CoreMIDI/MIDIServices.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t MIDISetupRef;

/*
 * There are no devices, so there is nothing for a setup to hold: the functions that make or change setups, devices,
 * entities and serial port owners fail with unimpErr, as the deprecated ones do on macOS 10.14.
 */
extern OSStatus MIDISetupCreate(MIDISetupRef *outSetup);
extern OSStatus MIDISetupDispose(MIDISetupRef setup);
extern OSStatus MIDISetupInstall(MIDISetupRef setup);
extern OSStatus MIDISetupGetCurrent(MIDISetupRef *outSetup);
extern OSStatus MIDISetupToData(MIDISetupRef setup, CFDataRef *outData);
extern OSStatus MIDISetupFromData(CFDataRef data, MIDISetupRef *outSetup);

extern OSStatus MIDIDeviceAddEntity(MIDIDeviceRef device, CFStringRef name, Boolean embedded,
    ItemCount numSourceEndpoints, ItemCount numDestinationEndpoints, MIDIEntityRef *newEntity);
extern OSStatus MIDIDeviceRemoveEntity(MIDIDeviceRef device, MIDIEntityRef entity);
extern OSStatus MIDIEntityAddOrRemoveEndpoints(MIDIEntityRef entity, ItemCount numSourceEndpoints,
    ItemCount numDestinationEndpoints);

extern OSStatus MIDISetupAddDevice(MIDIDeviceRef device);
extern OSStatus MIDISetupRemoveDevice(MIDIDeviceRef device);
extern OSStatus MIDISetupAddExternalDevice(MIDIDeviceRef device);
extern OSStatus MIDISetupRemoveExternalDevice(MIDIDeviceRef device);

extern OSStatus MIDIGetSerialPortOwner(CFStringRef portName, CFStringRef *outDriverName);
extern OSStatus MIDISetSerialPortOwner(CFStringRef portName, CFStringRef driverName);
extern OSStatus MIDIGetSerialPortDrivers(CFArrayRef *outDriverNames);

extern OSStatus MIDIExternalDeviceCreate(CFStringRef name, CFStringRef manufacturer, CFStringRef model,
    MIDIDeviceRef *outDevice);

#ifdef __cplusplus
}
#endif

#endif // __MIDISetup_h__
