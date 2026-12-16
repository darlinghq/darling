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

// The Notification Manager: a request that tells the user that an application wants attention (Inside Macintosh: Processes,
// chapter 5)
#ifndef _Carbon_Notification_H_
#define _Carbon_Notification_H_

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { nmType = 8 };

struct NMRec;
typedef struct NMRec NMRec;
typedef NMRec* NMRecPtr;
typedef void (*NMProcPtr)(NMRecPtr nmReqPtr);
typedef NMProcPtr NMUPP;

#pragma pack(push, 2)
struct NMRec {
	QElemPtr qLink;
	short qType;         // nmType
	short nmFlags;
	SRefCon nmPrivate;
	short nmReserved;
	short nmMark;        // 0, or 1 to mark the application in the Application menu
	Handle nmIcon;
	Handle nmSound;      // NULL for none, (Handle) -1 for the system alert sound, or an 'snd ' resource
	StringPtr nmStr;     // the text of an alert, or NULL
	NMUPP nmResp;        // called after the notification was given; (NMUPP) -1 removes the request then
	SRefCon nmRefCon;
};
#pragma pack(pop)

NMUPP NewNMUPP(NMProcPtr userRoutine);
void DisposeNMUPP(NMUPP userUPP);
void InvokeNMUPP(NMRecPtr nmReqPtr, NMUPP userUPP);

#ifndef __LP64__
// Adds a request to the queue: nmTypErr if qType is not nmType. Removes it: nmTypErr if qType is not nmType, qErr if the
// request is not in the queue.
OSErr NMInstall(NMRecPtr nmReqPtr);
OSErr NMRemove(NMRecPtr nmReqPtr);
#endif

#ifdef __cplusplus
}
#endif

#endif
