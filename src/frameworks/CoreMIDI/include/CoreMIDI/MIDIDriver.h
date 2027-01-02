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

#ifndef __MIDIDriver_h__
#define __MIDIDriver_h__

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <CoreMIDI/MIDIServices.h>
#include <CoreMIDI/MIDISetup.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MIDIDriverInterface MIDIDriverInterface;
typedef MIDIDriverInterface **MIDIDriverRef;
typedef MIDIObjectRef MIDIDeviceListRef;

struct MIDIDriverInterface
{
    IUNKNOWN_C_GUTS;
    OSStatus (*FindDevices)(MIDIDriverRef self, MIDIDeviceListRef devList);
    OSStatus (*Start)(MIDIDriverRef self, MIDIDeviceListRef devList);
    OSStatus (*Stop)(MIDIDriverRef self);
    OSStatus (*Configure)(MIDIDriverRef self, MIDIDeviceRef device);
    OSStatus (*Send)(MIDIDriverRef self, const MIDIPacketList *pktlist, void *destRefCon1, void *destRefCon2);
    OSStatus (*EnableSource)(MIDIDriverRef self, MIDIEndpointRef src, Boolean enabled);
    OSStatus (*Flush)(MIDIDriverRef self, MIDIEndpointRef dest, void *destRefCon1, void *destRefCon2);
    OSStatus (*Monitor)(MIDIDriverRef self, MIDIEndpointRef dest, const MIDIPacketList *pktlist);
};

#define kMIDIDriverTypeID CFUUIDGetConstantUUIDWithBytes(NULL, \
    0xEC, 0xDE, 0x95, 0x74, 0x0F, 0xE4, 0x11, 0xD4, 0xBB, 0x1A, 0x00, 0x50, 0xE4, 0xCE, 0xA5, 0x26)
#define kMIDIDriverInterfaceID CFUUIDGetConstantUUIDWithBytes(NULL, \
    0x49, 0xDF, 0xCA, 0x9E, 0x0F, 0xE5, 0x11, 0xD4, 0x95, 0x0D, 0x00, 0x50, 0xE4, 0xCE, 0xA5, 0x26)
#define kMIDIDriverInterface2ID CFUUIDGetConstantUUIDWithBytes(NULL, \
    0x43, 0xC9, 0x8C, 0x3C, 0x30, 0x6C, 0x11, 0xD5, 0xAF, 0x73, 0x00, 0x30, 0x65, 0xA8, 0x30, 0x1E)

extern const CFStringRef kMIDIDriverPropertyUsesSerial;

/* No drivers are loaded: no driver has devices, and none can be made. */
extern OSStatus MIDIDeviceCreate(MIDIDriverRef owner, CFStringRef name, CFStringRef manufacturer, CFStringRef model,
    MIDIDeviceRef *outDevice);
extern OSStatus MIDIDeviceDispose(MIDIDeviceRef device);
extern ItemCount MIDIDeviceListGetNumberOfDevices(MIDIDeviceListRef devList);
extern MIDIDeviceRef MIDIDeviceListGetDevice(MIDIDeviceListRef devList, ItemCount index0);
extern OSStatus MIDIDeviceListAddDevice(MIDIDeviceListRef devList, MIDIDeviceRef dev);
extern OSStatus MIDIDeviceListDispose(MIDIDeviceListRef devList);
extern OSStatus MIDIEndpointSetRefCons(MIDIEndpointRef endpt, void *ref1, void *ref2);
extern OSStatus MIDIEndpointGetRefCons(MIDIEndpointRef endpt, void **ref1, void **ref2);
extern CFRunLoopRef MIDIGetDriverIORunLoop(void);
extern MIDIDeviceListRef MIDIGetDriverDeviceList(MIDIDriverRef driver);
extern OSStatus MIDIDriverEnableMonitoring(MIDIDriverRef driver, Boolean enabled);

#ifdef __cplusplus
}
#endif

#endif // __MIDIDriver_h__
