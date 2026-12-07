/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// Open Transport: AppleTalk and protocol-level definitions. There is no
// AppleTalk stack: the structures exist so that programs compile, and every
// AppleTalk provider fails to open. See OpenTransport.h.

#ifndef _OSSERVICES_OPENTRANSPORTPROTOCOL_H
#define _OSSERVICES_OPENTRANSPORTPROTOCOL_H

#include <OSServices/OpenTransportProviders.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__LP64__)

/* the structures use the 68K (2-byte) alignment of the Mac OS X headers */
#pragma options align=mac68k

#define kDDPName "ddp"
#define kATPName "atp"
#define kADSPName "adsp"
#define kNBPName "nbp"
#define kPAPName "pap"
#define kASPName "asp"
#define kZIPName "zip"

enum {
	AF_ATALK_DDP = 0x0100,
	AF_ATALK_DDPNBP = 0x0101,
	AF_ATALK_NBP = 0x0102,
	AF_ATALK_MNODE = 0x0103
};

enum {
	kNBPMaxNameLength = 32,
	kNBPMaxTypeLength = 32,
	kNBPMaxZoneLength = 32,
	kNBPSlushLength = 9,
	kNBPMaxEntityLength = (kNBPMaxNameLength + kNBPMaxTypeLength + kNBPMaxZoneLength + 3),
	kNBPEntityBufferSize = (kNBPMaxNameLength + kNBPMaxTypeLength + kNBPMaxZoneLength + kNBPSlushLength),
	kNBPWildCard = 0x3D,
	kNBPImbeddedWildCard = 0xC5,
	kNBPDefaultZone = 0x2A,
	kZIPMaxZoneLength = kNBPMaxZoneLength
};

typedef struct DDPAddress {
	OTAddressType fAddressType;
	UInt16 fNetwork;
	UInt8 fNodeID;
	UInt8 fSocket;
	UInt8 fDDPType;
	UInt8 fPad;
} DDPAddress;

typedef struct NBPAddress {
	OTAddressType fAddressType;
	UInt8 fNBPNameBuffer[kNBPEntityBufferSize];
} NBPAddress;

typedef struct DDPNBPAddress {
	OTAddressType fAddressType;
	UInt16 fNetwork;
	UInt8 fNodeID;
	UInt8 fSocket;
	UInt8 fDDPType;
	UInt8 fPad;
	UInt8 fNBPNameBuffer[kNBPEntityBufferSize];
} DDPNBPAddress;


extern void OTInitDDPAddress(DDPAddress* addr, UInt16 net, UInt8 node, UInt8 socket, UInt8 type);
extern OTByteCount OTInitNBPAddress(NBPAddress* addr, const char* str);

#pragma options align=reset

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
