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
#import <CoreMIDI/MIDICIProfile.h>
#import <CoreMIDI/MIDICIProfileState.h>
#import <CoreMIDI/MIDICISession.h>
#import <CoreMIDI/BLEMIDIAccessor.h>
#import <CoreMIDI/MIDINetworkSession.h>
#import <CoreMIDI/MIDINetworkHost.h>
#import <CoreMIDI/MIDINetworkConnection.h>

typedef UInt32 MIDIClientRef;
typedef UInt32 MIDIEndpointRef;
typedef UInt32 MIDIObjectRef;
typedef UInt32 MIDIDeviceRef;
typedef UInt32 MIDIEntityRef;
typedef void (*MIDINotifyProc)(const void* message, void* refCon);
typedef void (^MIDINotifyBlock)(const void* message);

OSStatus MIDIClientCreate(CFStringRef name, MIDINotifyProc notifyProc, void* notifyRefCon, MIDIClientRef* outClient);
OSStatus MIDIClientCreateWithBlock(CFStringRef name, MIDIClientRef* outClient, MIDINotifyBlock notifyBlock);
OSStatus MIDIClientDispose(MIDIClientRef client);
void* MIDIConfigCheckVirginState(void);
void* MIDIConfigDelete(void);
void* MIDIConfigDuplicate(void);
void* MIDIConfigExists(void);
void* MIDIConfigGetCurrent(void);
void* MIDIConfigGetList(void);
void* MIDIConfigInstall(void);
void* MIDIConfigNew(void);
void* MIDIConfigRename(void);
void* MIDIDestinationCreate(void);
void* MIDIDestinationCreateWithBlock(void);
void* MIDIDeviceAddEntity(void);
void* MIDIDeviceCreate(void);
void* MIDIDeviceDBGetManufModelProperties(void);
void* MIDIDeviceDBGetManufacturers(void);
void* MIDIDeviceDBGetModels(void);
void* MIDIDeviceDispose(void);
void* MIDIDeviceGetEntity(void);
void* MIDIDeviceGetNumberOfEntities(void);
void* MIDIDeviceListAddDevice(void);
void* MIDIDeviceListDispose(void);
void* MIDIDeviceListGetDevice(void);
void* MIDIDeviceListGetNumberOfDevices(void);
void* MIDIDeviceRemoveEntity(void);
void* MIDIDriverEnableMonitoring(void);
void* MIDIEndpointDispose(void);
void* MIDIEndpointGetEntity(void);
void* MIDIEndpointGetRefCons(void);
void* MIDIEndpointSetRefCons(void);
void* MIDIEntityAddOrRemoveEndpoints(void);
void* MIDIEntityGetDestination(void);
void* MIDIEntityGetDevice(void);
UInt32 MIDIEntityGetNumberOfDestinations(MIDIEntityRef entity);
UInt32 MIDIEntityGetNumberOfSources(MIDIEntityRef entity);
void* MIDIEntityGetSource(void);
void* MIDIExternalDeviceCreate(void);
void* MIDIFlushOutput(void);
void* MIDIGet32BitOnlyDrivers(void);
MIDIEndpointRef MIDIGetDestination(UInt32 destIndex);
MIDIObjectRef MIDIGetDevice(UInt32 deviceIndex);
void* MIDIGetDriverDeviceList(void);
void* MIDIGetDriverIORunLoop(void);
MIDIObjectRef MIDIGetExternalDevice(UInt32 deviceIndex);
UInt32 MIDIGetNumberOfDestinations(void);
UInt32 MIDIGetNumberOfDevices(void);
UInt32 MIDIGetNumberOfExternalDevices(void);
UInt32 MIDIGetNumberOfSources(void);
void* MIDIGetSerialPortDrivers(void);
void* MIDIGetSerialPortOwner(void);
MIDIEndpointRef MIDIGetSource(UInt32 sourceIndex);
void* MIDIInputPortCreate(void);
void* MIDIInputPortCreateWithBlock(void);
void* MIDIObjectFindByUniqueID(void);
void* MIDIObjectGetDataProperty(void);
void* MIDIObjectGetDictionaryProperty(void);
void* MIDIObjectGetIntegerProperty(void);
void* MIDIObjectGetProperties(void);
void* MIDIObjectGetStringProperty(void);
void* MIDIObjectRemoveProperty(void);
void* MIDIObjectSetDataProperty(void);
void* MIDIObjectSetDictionaryProperty(void);
void* MIDIObjectSetIntegerProperty(void);
void* MIDIObjectSetStringProperty(void);
void* MIDIOutputPortCreate(void);
MIDIPacket *MIDIPacketListAdd(MIDIPacketList *pktlist, ByteCount listSize, MIDIPacket *curPacket, MIDITimeStamp time, ByteCount nData, const Byte *data);
MIDIPacket *MIDIPacketListInit(MIDIPacketList *pktlist);
void* MIDIPortConnectSource(void);
void* MIDIPortDisconnectSource(void);
void* MIDIPortDispose(void);
void* MIDIReceived(void);
void* MIDIRestart(void);
void* MIDISend(void);
void* MIDISendSysex(void);
void* MIDIServerIs32Bit(void);
void* MIDIServerRun(void);
void* MIDISetNotificationRunLoop(void);
void* MIDISetSerialPortOwner(void);
void* MIDISetupAddDevice(void);
void* MIDISetupAddExternalDevice(void);
void* MIDISetupCreate(void);
void* MIDISetupDispose(void);
void* MIDISetupFromData(void);
void* MIDISetupGetCurrent(void);
void* MIDISetupInstall(void);
void* MIDISetupRemoveDevice(void);
void* MIDISetupRemoveExternalDevice(void);
void* MIDISetupToData(void);
void* MIDISourceCreate(void);
void* MIDIThruConnectionCreate(void);
void* MIDIThruConnectionDispose(void);
void* MIDIThruConnectionFind(void);
void* MIDIThruConnectionGetParams(void);
void* MIDIThruConnectionParamsInitialize(void);
void* MIDIThruConnectionSetParams(void);
void* MIDITimerTaskCreate(void);
void* MIDITimerTaskDispose(void);
void* MIDITimerTaskSetNextWakeTime(void);

#endif
