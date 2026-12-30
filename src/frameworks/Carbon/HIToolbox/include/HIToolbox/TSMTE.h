// Copyright (C) 2026 Lubos Dolezel

#ifndef _HITOOLBOX_TSMTE_H_
#define _HITOOLBOX_TSMTE_H_

#include <HIToolbox/Dialogs.h>
#include <HIToolbox/TextEdit.h>
#include <HIToolbox/TextServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
enum {
	kTSMTESignature = 'tmTE',
	kTSMTEInterfaceType = kTSMTEDocumentInterfaceType,
	kTSMTEAutoScroll = 1
};
typedef void (*TSMTEPreUpdateProcPtr)(TEHandle textH, long refCon);
typedef void (*TSMTEPostUpdateProcPtr)(TEHandle textH, long fixLen, long inputAreaStart, long inputAreaEnd,
	long pinStart, long pinEnd, long refCon);
typedef TSMTEPreUpdateProcPtr TSMTEPreUpdateUPP;
typedef TSMTEPostUpdateProcPtr TSMTEPostUpdateUPP;

#pragma pack(push, 2)
typedef struct TSMTERec {
	TEHandle textH;
	TSMTEPreUpdateUPP preUpdateProc;
	TSMTEPostUpdateUPP postUpdateProc;
	long updateFlag;
	long refCon;
} TSMTERec, *TSMTERecPtr, **TSMTERecHandle;
#pragma pack(pop)

TSMTEPreUpdateUPP NewTSMTEPreUpdateUPP(TSMTEPreUpdateProcPtr userRoutine);
TSMTEPostUpdateUPP NewTSMTEPostUpdateUPP(TSMTEPostUpdateProcPtr userRoutine);
void DisposeTSMTEPreUpdateUPP(TSMTEPreUpdateUPP userUPP);
void DisposeTSMTEPostUpdateUPP(TSMTEPostUpdateUPP userUPP);
void InvokeTSMTEPreUpdateUPP(TEHandle textH, long refCon, TSMTEPreUpdateUPP userUPP);
void InvokeTSMTEPostUpdateUPP(TEHandle textH, long fixLen, long inputAreaStart, long inputAreaEnd,
	long pinStart, long pinEnd, long refCon, TSMTEPostUpdateUPP userUPP);

Boolean IsTSMTEDialog(DialogRef dialog);
TSMDocumentID GetTSMTEDialogDocumentID(DialogRef dialog);
TSMTERecHandle GetTSMTEDialogTSMTERecHandle(DialogRef dialog);
void SetTSMTEDialogDocumentID(DialogRef dialog, TSMDocumentID documentID);
void SetTSMTEDialogTSMTERecHandle(DialogRef dialog, TSMTERecHandle tsmteRecHandle);
#endif

#ifdef __cplusplus
}
#endif

#endif
