/* Copyright (C) 2026 Lubos Dolezel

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

#ifndef _OSSERVICES_SCSI_H
#define _OSSERVICES_SCSI_H

#include <CoreServices/MacTypes.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

enum {
	SCSINop = 0x00,
	SCSIExecIO = 0x01,
	SCSIBusInquiry = 0x03,
	SCSIReleaseQ = 0x04,
	SCSIAbortCommand = 0x10,
	SCSIResetBus = 0x11,
	SCSIResetDevice = 0x12,
	SCSITerminateIO = 0x13,
	scsiErrorBase = -7936,
	scsiNoHBA = scsiErrorBase + 52,
	scsiPBLengthError = scsiErrorBase + 64,
	scsiFunctionNotAvailable = scsiErrorBase + 65,
};

typedef void (*SCSICallbackProcPtr)(void* scsiPB);
typedef SCSICallbackProcPtr SCSICallbackUPP;

#pragma options align=mac68k
typedef struct DeviceIdent {
	UInt8 diReserved;
	UInt8 bus;
	UInt8 targetID;
	UInt8 LUN;
} DeviceIdent;

struct SCSIHdr;

typedef struct SCSI_PB {
	struct SCSIHdr* qLink;
	short scsiReserved1;
	UInt16 scsiPBLength;
	UInt8 scsiFunctionCode;
	UInt8 scsiReserved2;
	volatile OSErr scsiResult;
	DeviceIdent scsiDevice;
	SCSICallbackUPP scsiCompletion;
	UInt32 scsiFlags;
	BytePtr scsiDriverStorage;
	Ptr scsiXPTprivate;
	long scsiReserved3;
} SCSI_PB;
#pragma options align=reset

SCSICallbackUPP NewSCSICallbackUPP(SCSICallbackProcPtr userRoutine);
void DisposeSCSICallbackUPP(SCSICallbackUPP userUPP);
void InvokeSCSICallbackUPP(void* scsiPB, SCSICallbackUPP userUPP);
OSErr SCSIAction(SCSI_PB* parameterBlock);

#ifdef __cplusplus
}
#endif
#endif

#endif
