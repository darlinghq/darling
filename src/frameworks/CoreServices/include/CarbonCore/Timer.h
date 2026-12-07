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

#ifndef TIMER_H_
#define TIMER_H_
#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void* QElemPtr;

void Microseconds(UnsignedWide* tickCount);

#pragma pack(push, 2)

enum {
	kTMTaskActive = (1L << 15)
};

typedef struct TMTask TMTask;
typedef TMTask* TMTaskPtr;
typedef void (*TimerProcPtr)(TMTaskPtr tmTaskPtr);
typedef TimerProcPtr TimerUPP;

struct TMTask {
	QElemPtr qLink;
	short qType;
	TimerUPP tmAddr;
	long tmCount;
	long tmWakeUp;
	long tmReserved;
};

#pragma pack(pop)

void InsTime(QElemPtr tmTaskPtr);
void InsXTime(QElemPtr tmTaskPtr);
void PrimeTime(QElemPtr tmTaskPtr, long count);
void RmvTime(QElemPtr tmTaskPtr);
OSErr InstallTimeTask(QElemPtr tmTaskPtr);
OSErr InstallXTimeTask(QElemPtr tmTaskPtr);
OSErr PrimeTimeTask(QElemPtr tmTaskPtr, long count);
OSErr RemoveTimeTask(QElemPtr tmTaskPtr);

#if !defined(CARBONCORE_EXPORT_UPP_FUNCTIONS)
#ifdef __cplusplus
inline TimerUPP NewTimerUPP(TimerProcPtr userRoutine) { return userRoutine; }
inline void DisposeTimerUPP(TimerUPP) { }
inline void InvokeTimerUPP(TMTaskPtr tmTaskPtr, TimerUPP userUPP) { (*userUPP)(tmTaskPtr); }
#else
#define NewTimerUPP(userRoutine) ((TimerUPP) userRoutine)
#define DisposeTimerUPP(userUPP)
#define InvokeTimerUPP(tmTaskPtr, userUPP) (*userUPP)(tmTaskPtr)
#endif
#endif

#ifdef __cplusplus
}
#endif

#endif
