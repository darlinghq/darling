#ifndef MACMEMORY_H
#define MACMEMORY_H
#include <stddef.h>
#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

void BlockMove(const void* src, void* dst, size_t count);
void BlockMoveData(const void* src, void* dst, size_t count);
void BlockMoveUncached(const void* src, void* dst, size_t count);
void BlockMoveDataUncached(const void* src, void* dst, size_t count);
void BlockZero(void* dst, size_t count);
void BlockZeroUncached(void* dst, size_t count);

Ptr NewPtr(long len);
Ptr NewPtrSys(long len);
Handle NewHandleSys(long size);
Ptr NewPtrClear(long len);
void DisposePtr(Ptr p);
void DisposeHandle(Handle handle);
Size GetHandleSize(Handle h);
void EmptyHandle(Handle h);
OSErr PtrToHand(const void* srcPtr, Handle* dstHndl, long size);
OSErr PtrToXHand(const void* srcPtr, Handle dstHndl, long size);
Handle NewHandle(long size);
Handle NewHandleClear(long size);
Handle NewEmptyHandle(void);
long GetPtrSize(Ptr ptr);
void SetPtrSize(Ptr p, long newSize);
void SetHandleSize(Handle h, long newSize);
long GetHandleSize(Handle h);
void ReallocateHandle(Handle h, Size byteCount);
void HLock(Handle h);
void HLockHi(Handle h);
void HUnlock(Handle h);
OSErr HandToHand(Handle* h);
OSErr HandAndHand(Handle h1, Handle h2);
OSErr PtrAndHand(const void* ptr1, Handle hand2, long size);

OSErr MemError(void);
SInt16 LMGetMemErr(void);
void LMSetMemErr(SInt16 value);
Handle RecoverHandle(Ptr p);
long MaxBlock(void);
long StackSpace(void);
void HPurge(Handle h);
void HNoPurge(Handle h);
Handle TempNewHandle(Size logicalSize, OSErr* resultCode);
Size TempMaxMem(Size* grow);
long TempFreeMem(void);
Size CompactMem(Size cbNeeded);
void PurgeMem(Size cbNeeded);
long FreeMem(void);
Size MaxMem(Size* grow);
Size CompactMemSys(Size cbNeeded);
Size MaxMemSys(Size* grow);
Handle GZSaveHnd(void);
void MoveHHi(Handle h);
void HSetRBit(Handle h);
void HClrRBit(Handle h);
SInt8 HGetState(Handle h);
void HSetState(Handle h, SInt8 flags);
void MoreMasters(void);
void MoreMasterPointers(UInt32 inCount);
void TempHLock(Handle h, OSErr* resultCode);
void TempHUnlock(Handle h, OSErr* resultCode);
void TempDisposeHandle(Handle h, OSErr* resultCode);
Ptr TempTopMem(void);
Ptr TopMem(void);
void ReserveMem(Size cbNeeded);
void PurgeSpace(long* total, long* contig);
long PurgeSpaceTotal(void);
long PurgeSpaceContiguous(void);
Boolean CheckAllHeaps(void);
Boolean IsHeapValid(void);
Boolean IsHandleValid(Handle h);
Boolean IsPointerValid(Ptr p);

#ifndef __LP64__
typedef struct Zone Zone;
typedef Zone* THz;
THz LMGetSysZone(void);
void LMSetSysZone(THz value);
THz LMGetApplZone(void);
void LMSetApplZone(THz value);

// The calls of the Mac OS 9 virtual memory manager. Mac OS X never supported holding or releasing pages, so all of
// them succeed and do nothing, whatever the address and the count.
OSErr HoldMemory(void* address, unsigned long count);
OSErr UnholdMemory(void* address, unsigned long count);
OSErr MakeMemoryResident(void* address, unsigned long count);
OSErr ReleaseMemoryData(void* address, unsigned long count);
OSErr MakeMemoryNonResident(void* address, unsigned long count);
OSErr FlushMemory(void* address, unsigned long count);
#endif

typedef long (*GrowZoneProcPtr)(Size cbNeeded);
typedef void (*PurgeProcPtr)(Handle blockToPurge);
typedef void (*UserFnProcPtr)(void* parameter);
typedef GrowZoneProcPtr GrowZoneUPP;
typedef PurgeProcPtr PurgeUPP;
typedef UserFnProcPtr UserFnUPP;
void SetGrowZone(GrowZoneUPP growZone);
GrowZoneUPP GetGrowZone(void);
GrowZoneUPP NewGrowZoneUPP(GrowZoneProcPtr userRoutine);
PurgeUPP NewPurgeUPP(PurgeProcPtr userRoutine);
UserFnUPP NewUserFnUPP(UserFnProcPtr userRoutine);
void DisposeGrowZoneUPP(GrowZoneUPP userUPP);
void DisposePurgeUPP(PurgeUPP userUPP);
void DisposeUserFnUPP(UserFnUPP userUPP);
long InvokeGrowZoneUPP(Size cbNeeded, GrowZoneUPP userUPP);
void InvokePurgeUPP(Handle blockToPurge, PurgeUPP userUPP);
void InvokeUserFnUPP(void* parameter, UserFnUPP userUPP);


#ifdef __cplusplus
}
#endif

#endif
