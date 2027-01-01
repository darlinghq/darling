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

typedef struct OTBuffer {
	void* fLink;
	void* fLink2;
	struct OTBuffer* fNext;
	UInt8* fData;
	ByteCount fLen;
	void* fSave;
	UInt8 fBand;
	UInt8 fType;
	UInt8 fPad1;
	UInt8 fFlags;
} OTBuffer;

typedef struct OTBufferInfo {
	OTBuffer* fBuffer;
	ByteCount fOffset;
	UInt8 fPad;
} OTBufferInfo;

#define OTInitBufferInfo(infoPtr, theBuffer) do { \
	(infoPtr)->fBuffer = (theBuffer); \
	(infoPtr)->fPad = (theBuffer)->fPad1; \
	(infoPtr)->fOffset = 0; \
} while (0)

extern OTByteCount OTBufferDataSize(OTBuffer* buffer);
extern Boolean OTReadBuffer(OTBufferInfo* buffer, void* dest, OTByteCount* len);
extern void OTReleaseBuffer(OTBuffer* buffer);
extern OTResult OTSetFirstClearBit(UInt8* bitMap, OTByteCount startBit, OTByteCount numBits);
extern Boolean OTClearBit(UInt8* bitMap, OTByteCount bitNo);
extern Boolean OTSetBit(UInt8* bitMap, OTByteCount bitNo);
extern Boolean OTTestBit(UInt8* bitMap, OTByteCount bitNo);

#define kDDPName "ddp"
#define kATPName "atp"
#define kADSPName "adsp"
#define kNBPName "nbp"
#define kPAPName "pap"
#define kASPName "asp"
#define kZIPName "zip"



extern void OTInitDDPAddress(DDPAddress* addr, UInt16 net, UInt8 node, UInt8 socket, UInt8 type);
extern OTByteCount OTInitNBPAddress(NBPAddress* addr, const char* str);

#pragma options align=reset

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
