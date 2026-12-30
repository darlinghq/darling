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

#ifndef __LP64__

#include <Print/PMApplication.h>
#include <CarbonCore/MixedModeCallable.h>

OSStatus PMSessionBeginDocument(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat)
{
	return PMSessionBeginCGDocumentNoDialog(printSession, printSettings, pageFormat);
}

OSStatus PMSessionEndDocument(PMPrintSession printSession)
{
	return PMSessionEndDocumentNoDialog(printSession);
}

OSStatus PMSessionBeginPage(PMPrintSession printSession, PMPageFormat pageFormat, const PMRect* pageFrame)
{
	return PMSessionBeginPageNoDialog(printSession, pageFormat, pageFrame);
}

OSStatus PMSessionEndPage(PMPrintSession printSession)
{
	return PMSessionEndPageNoDialog(printSession);
}

PMSheetDoneUPP NewPMSheetDoneUPP(PMSheetDoneProcPtr userRoutine)
{
	return userRoutine;
}

PMItemUPP NewPMItemUPP(PMItemProcPtr userRoutine)
{
	return userRoutine;
}

PMPrintDialogInitUPP NewPMPrintDialogInitUPP(PMPrintDialogInitProcPtr userRoutine)
{
	return userRoutine;
}

PMPageSetupDialogInitUPP NewPMPageSetupDialogInitUPP(PMPageSetupDialogInitProcPtr userRoutine)
{
	return userRoutine;
}

void DisposePMSheetDoneUPP(PMSheetDoneUPP userUPP) { }

void DisposePMItemUPP(PMItemUPP userUPP) { }

void DisposePMPrintDialogInitUPP(PMPrintDialogInitUPP userUPP) { }

void DisposePMPageSetupDialogInitUPP(PMPageSetupDialogInitUPP userUPP) { }

void InvokePMSheetDoneUPP(PMPrintSession printSession, WindowRef documentWindow, Boolean accepted, PMSheetDoneUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(printSession, documentWindow, accepted);
}

void InvokePMItemUPP(DialogRef theDialog, short item, PMItemUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(theDialog, item);
}

void InvokePMPrintDialogInitUPP(PMPrintSettings printSettings, PMDialog *theDialog, PMPrintDialogInitUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(printSettings, theDialog);
}

void InvokePMPageSetupDialogInitUPP(PMPageFormat pageFormat, PMDialog *theDialog, PMPageSetupDialogInitUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(pageFormat, theDialog);
}

OSStatus PMSessionBeginCGDocument(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat)
{
	return PMSessionBeginCGDocumentNoDialog(printSession, printSettings, pageFormat);
}

OSStatus PMSessionEnablePrinterPresets(PMPrintSession session, CFStringRef graphicsType)
{
	if (!graphicsType)
		return kPMInvalidParameter;
	// There are no print queues or printer presets.
	return PMSessionError(session) == kPMInvalidPrintSession ? kPMInvalidPrintSession : kPMNotImplemented;
}

OSStatus PMSessionDisablePrinterPresets(PMPrintSession session)
{
	if (PMSessionError(session) == kPMInvalidPrintSession)
		return kPMInvalidPrintSession;
	// The panel has no presets to hide.
	return noErr;
}

#endif
