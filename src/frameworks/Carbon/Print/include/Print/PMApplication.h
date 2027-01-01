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

#ifndef _Print_PMApplication_H_
#define _Print_PMApplication_H_

#include <ApplicationServices/ApplicationServices.h>

#ifndef __LP64__
#include <HIToolbox/Dialogs.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif

#ifndef __LP64__
// The calls of a document that show the progress of the printing; they make the document in the
// session like the calls of PrintCore that have no dialog
OSStatus PMSessionBeginDocument(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat);
OSStatus PMSessionEndDocument(PMPrintSession printSession);
OSStatus PMSessionBeginPage(PMPrintSession printSession, PMPageFormat pageFormat, const PMRect* pageFrame);
OSStatus PMSessionEndPage(PMPrintSession printSession);

// The dialogs of the page format and of the print settings. *accepted is false when the user cancelled.
// The dialogs are shown as sheets of the document window when the session is told to use sheets: they
// return at once and the procedure is called with the result
typedef void (*PMSheetDoneProcPtr)(PMPrintSession printSession, WindowRef documentWindow, Boolean accepted);
typedef PMSheetDoneProcPtr PMSheetDoneUPP;
OSStatus PMSessionUseSheets(PMPrintSession printSession, WindowRef documentWindow, PMSheetDoneUPP sheetDoneProc);


typedef struct OpaquePMDialog *PMDialog;
typedef void (*PMItemProcPtr)(DialogRef theDialog, short item);
typedef void (*PMPrintDialogInitProcPtr)(PMPrintSettings printSettings, PMDialog *theDialog);
typedef void (*PMPageSetupDialogInitProcPtr)(PMPageFormat pageFormat, PMDialog *theDialog);
typedef PMItemProcPtr PMItemUPP;
typedef PMPrintDialogInitProcPtr PMPrintDialogInitUPP;
typedef PMPageSetupDialogInitProcPtr PMPageSetupDialogInitUPP;

PMSheetDoneUPP NewPMSheetDoneUPP(PMSheetDoneProcPtr userRoutine);
PMItemUPP NewPMItemUPP(PMItemProcPtr userRoutine);
PMPrintDialogInitUPP NewPMPrintDialogInitUPP(PMPrintDialogInitProcPtr userRoutine);
PMPageSetupDialogInitUPP NewPMPageSetupDialogInitUPP(PMPageSetupDialogInitProcPtr userRoutine);
void DisposePMSheetDoneUPP(PMSheetDoneUPP userUPP);
void DisposePMItemUPP(PMItemUPP userUPP);
void DisposePMPrintDialogInitUPP(PMPrintDialogInitUPP userUPP);
void DisposePMPageSetupDialogInitUPP(PMPageSetupDialogInitUPP userUPP);
void InvokePMSheetDoneUPP(PMPrintSession printSession, WindowRef documentWindow, Boolean accepted, PMSheetDoneUPP userUPP);
void InvokePMItemUPP(DialogRef theDialog, short item, PMItemUPP userUPP);
void InvokePMPrintDialogInitUPP(PMPrintSettings printSettings, PMDialog *theDialog, PMPrintDialogInitUPP userUPP);
void InvokePMPageSetupDialogInitUPP(PMPageFormat pageFormat, PMDialog *theDialog, PMPageSetupDialogInitUPP userUPP);

OSStatus PMSessionBeginCGDocument(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat);

OSStatus PMSessionEnablePrinterPresets(PMPrintSession session, CFStringRef graphicsType);
OSStatus PMSessionDisablePrinterPresets(PMPrintSession session);
OSStatus PMSessionPrintDialogMain(PMPrintSession printSession, PMPrintSettings printSettings,
		PMPageFormat constPageFormat, Boolean *accepted, PMPrintDialogInitUPP myInitProc);
OSStatus PMSessionPageSetupDialogMain(PMPrintSession printSession, PMPageFormat pageFormat,
		Boolean *accepted, PMPageSetupDialogInitUPP myInitProc);

OSStatus PMSessionPageSetupDialogInit(PMPrintSession printSession, PMPageFormat pageFormat, PMDialog *newDialog);
OSStatus PMSessionPrintDialogInit(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat constPageFormat, PMDialog *newDialog);
OSStatus PMBeginDocument(PMPrintSettings printSettings, PMPageFormat pageFormat, PMPrintContext *printContext);
OSStatus PMEndDocument(PMPrintContext printContext);
OSStatus PMBeginPage(PMPrintContext printContext, const PMRect *pageFrame);
OSStatus PMEndPage(PMPrintContext printContext);
OSStatus PMPrintDialogInitWithPageFormat(PMPrintSettings printSettings, PMPageFormat constPageFormat, PMDialog *newDialog);
OSStatus PMPrintDialogMain(PMPrintSettings printSettings, PMPageFormat constPageFormat, Boolean *accepted, PMPrintDialogInitUPP myInitProc);
OSStatus PMPageSetupDialogMain(PMPageFormat pageFormat, Boolean *accepted, PMPageSetupDialogInitUPP myInitProc);
OSStatus PMGetDialogPtr(PMDialog pmDialog, DialogRef *theDialog);
OSStatus PMGetModalFilterProc(PMDialog pmDialog, ModalFilterUPP *filterProc);
OSStatus PMSetModalFilterProc(PMDialog pmDialog, ModalFilterUPP filterProc);
OSStatus PMGetItemProc(PMDialog pmDialog, PMItemUPP *itemProc);
OSStatus PMSetItemProc(PMDialog pmDialog, PMItemUPP itemProc);
OSStatus PMGetDialogAccepted(PMDialog pmDialog, Boolean *process);
OSStatus PMSetDialogAccepted(PMDialog pmDialog, Boolean process);
OSStatus PMGetDialogDone(PMDialog pmDialog, Boolean *done);
OSStatus PMSetDialogDone(PMDialog pmDialog, Boolean done);

OSStatus PMPageSetupDialog(PMPageFormat pageFormat, Boolean *accepted);
OSStatus PMPrintDialog(PMPrintSettings printSettings, PMPageFormat constPageFormat, Boolean *accepted);
OSStatus PMPageSetupDialogInit(PMPageFormat pageFormat, PMDialog *newDialog);
OSStatus PMPrintDialogInit(PMPrintSettings printSettings, PMDialog *newDialog);

OSStatus PMSessionPageSetupDialog(PMPrintSession printSession, PMPageFormat pageFormat, Boolean* accepted);
OSStatus PMSessionPrintDialog(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat constPageFormat, Boolean* accepted);
#endif

#ifdef __cplusplus
}
#endif

#endif
