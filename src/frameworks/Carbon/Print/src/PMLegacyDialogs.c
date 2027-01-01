/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <Print/PMApplication.h>
#include <stdlib.h>

extern PMPrintSession _PMCopyLegacySession(void);

struct OpaquePMDialog {
	PMPrintSession session;
	PMPageFormat format;
	PMPrintSettings settings;
	DialogRef dialog;
	ModalFilterUPP filter;
	PMItemUPP item;
	Boolean accepted, done;
	struct OpaquePMDialog *next;
};

static __thread PMDialog gDialogs, gModalDialog;

static PMDialog findDialog(PMDialog dialog)
{
	for (PMDialog entry = gDialogs; entry; entry = entry->next)
		if (entry == dialog)
			return entry;
	return NULL;
}

static void disposeDialog(PMDialog dialog)
{
	PMDialog *link = &gDialogs;
	while (*link && *link != dialog)
		link = &(*link)->next;
	if (!*link)
		return;
	*link = dialog->next;
	DisposeDialog(dialog->dialog);
	PMRelease(dialog->session);
	PMRelease(dialog->format);
	if (dialog->settings)
		PMRelease(dialog->settings);
	free(dialog);
}

static OSStatus initDialog(PMPrintSession session, PMPageFormat format, PMPrintSettings settings, PMDialog *result)
{
	double scale;
	UInt32 copies;
	if (!result)
		return kPMInvalidParameter;
	*result = NULL;
	if (PMSessionError(session) == kPMInvalidPrintSession)
		return kPMInvalidPrintSession;
	if (PMGetScale(format, &scale) != noErr)
		return kPMInvalidPageFormat;
	if (settings && PMGetCopies(settings, &copies) != noErr)
		return kPMInvalidPrintSettings;
	PMDialog record = calloc(1, sizeof(*record));
	if (!record)
		return memFullErr;
	AlertStdCFStringAlertParamRec params;
	GetStandardAlertDefaultParams(&params, kStdCFStringAlertVersionOne);
	params.cancelText = kAlertDefaultCancelText;
	params.cancelButton = kAlertStdAlertCancelButton;
	// GUESS: the Carbon accessory dialog precedes the session panel so custom items have a DialogRef.
	OSStatus status = CreateStandardAlert(kAlertPlainAlert,
		settings ? CFSTR("Print") : CFSTR("Page Setup"), NULL, &params, &record->dialog);
	if (status != noErr) {
		free(record);
		return status;
	}
	PMRetain(session);
	PMRetain(format);
	if (settings)
		PMRetain(settings);
	record->session = session;
	record->format = format;
	record->settings = settings;
	record->next = gDialogs;
	gDialogs = record;
	*result = record;
	return noErr;
}

OSStatus PMSessionPageSetupDialogInit(PMPrintSession printSession, PMPageFormat pageFormat, PMDialog *newDialog)
{
	return initDialog(printSession, pageFormat, NULL, newDialog);
}

OSStatus PMSessionPrintDialogInit(PMPrintSession printSession, PMPrintSettings printSettings,
		PMPageFormat constPageFormat, PMDialog *newDialog)
{
	if (!printSettings)
		return kPMInvalidPrintSettings;
	if (constPageFormat)
		return initDialog(printSession, constPageFormat, printSettings, newDialog);
	PMPageFormat format;
	OSStatus status = PMCreatePageFormat(&format);
	if (status == noErr) {
		status = PMSessionDefaultPageFormat(printSession, format);
		if (status == noErr)
			status = initDialog(printSession, format, printSettings, newDialog);
		PMRelease(format);
	}
	return status;
}

static Boolean filterDialog(DialogRef dialog, EventRecord *event, DialogItemIndex *item)
{
	PMDialog record = gModalDialog;
	if (record->filter && InvokeModalFilterUPP(dialog, event, item, record->filter))
		return true;
	return StdFilterProc(dialog, event, item);
}

static OSStatus runDialog(PMDialog record, Boolean *accepted)
{
	PMDialog previous = gModalDialog;
	gModalDialog = record;
	if (!record->done) {
		ShowWindow(GetDialogWindow(record->dialog));
		SelectWindow(GetDialogWindow(record->dialog));
	}
	while (!record->done) {
		DialogItemIndex item = 0;
		ModalDialog(filterDialog, &item);
		if (record->item)
			InvokePMItemUPP(record->dialog, item, record->item);
		if (!record->done && (item == kAlertStdAlertOKButton || item <= kAlertStdAlertCancelButton)) {
			record->accepted = item == kAlertStdAlertOKButton;
			record->done = true;
		}
	}
	gModalDialog = previous;
	*accepted = record->accepted;
	return noErr;
}

static PMDialog pendingDialog(PMPrintSession session, PMPageFormat format, PMPrintSettings settings)
{
	for (PMDialog dialog = gDialogs; dialog; dialog = dialog->next)
		if (dialog != gModalDialog && dialog->session == session &&
			(!format || dialog->format == format) && dialog->settings == settings)
			return dialog;
	return NULL;
}

OSStatus PMSessionPrintDialogMain(PMPrintSession printSession, PMPrintSettings printSettings,
		PMPageFormat constPageFormat, Boolean *accepted, PMPrintDialogInitUPP myInitProc)
{
	if (!accepted)
		return kPMInvalidParameter;
	*accepted = false;
	PMDialog dialog = pendingDialog(printSession, constPageFormat, printSettings);
	if (!dialog && !myInitProc)
		return PMSessionPrintDialog(printSession, printSettings, constPageFormat, accepted);
	OSStatus status = dialog ? noErr : PMSessionPrintDialogInit(printSession, printSettings, constPageFormat, &dialog);
	if (status != noErr)
		return status;
	PMDialog original = dialog;
	if (myInitProc)
		InvokePMPrintDialogInitUPP(printSettings, &dialog, myInitProc);
	Boolean doneByInitializer = findDialog(dialog) && dialog->done;
	status = findDialog(dialog) ? runDialog(dialog, accepted) : kPMInvalidObject;
	if (dialog != original)
		disposeDialog(dialog);
	disposeDialog(original);
	if (status == noErr && *accepted && !doneByInitializer)
		status = PMSessionPrintDialog(printSession, printSettings, constPageFormat, accepted);
	return status;
}

OSStatus PMSessionPageSetupDialogMain(PMPrintSession printSession, PMPageFormat pageFormat,
		Boolean *accepted, PMPageSetupDialogInitUPP myInitProc)
{
	if (!accepted)
		return kPMInvalidParameter;
	*accepted = false;
	PMDialog dialog = pendingDialog(printSession, pageFormat, NULL);
	if (!dialog && !myInitProc)
		return PMSessionPageSetupDialog(printSession, pageFormat, accepted);
	OSStatus status = dialog ? noErr : PMSessionPageSetupDialogInit(printSession, pageFormat, &dialog);
	if (status != noErr)
		return status;
	PMDialog original = dialog;
	if (myInitProc)
		InvokePMPageSetupDialogInitUPP(pageFormat, &dialog, myInitProc);
	Boolean doneByInitializer = findDialog(dialog) && dialog->done;
	status = findDialog(dialog) ? runDialog(dialog, accepted) : kPMInvalidObject;
	if (dialog != original)
		disposeDialog(dialog);
	disposeDialog(original);
	if (status == noErr && *accepted && !doneByInitializer)
		status = PMSessionPageSetupDialog(printSession, pageFormat, accepted);
	return status;
}

OSStatus PMBeginDocument(PMPrintSettings printSettings, PMPageFormat pageFormat, PMPrintContext *printContext)
{
	if (!printContext)
		return kPMInvalidParameter;
	*printContext = NULL;
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionBeginDocumentNoDialog(session, printSettings, pageFormat);
	if (status != noErr)
		PMRelease(session);
	else
		*printContext = (PMPrintContext) session;
	return status;
}

OSStatus PMEndDocument(PMPrintContext printContext)
{
	OSStatus status = PMSessionEndDocument((PMPrintSession) printContext);
	if (status == noErr)
		PMRelease((PMPrintSession) printContext);
	return status;
}

OSStatus PMBeginPage(PMPrintContext printContext, const PMRect *pageFrame)
{
	return PMSessionBeginPage((PMPrintSession) printContext, NULL, pageFrame);
}

OSStatus PMEndPage(PMPrintContext printContext)
{
	return PMSessionEndPage((PMPrintSession) printContext);
}

OSStatus PMPageSetupDialog(PMPageFormat pageFormat, Boolean *accepted)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPageSetupDialogMain(session, pageFormat, accepted, NULL);
	PMRelease(session);
	return status;
}

OSStatus PMPrintDialog(PMPrintSettings printSettings, PMPageFormat constPageFormat, Boolean *accepted)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPrintDialogMain(session, printSettings, constPageFormat, accepted, NULL);
	PMRelease(session);
	return status;
}

OSStatus PMPageSetupDialogInit(PMPageFormat pageFormat, PMDialog *newDialog)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPageSetupDialogInit(session, pageFormat, newDialog);
	PMRelease(session);
	return status;
}

OSStatus PMPrintDialogInit(PMPrintSettings printSettings, PMDialog *newDialog)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPrintDialogInit(session, printSettings, NULL, newDialog);
	PMRelease(session);
	return status;
}

OSStatus PMPrintDialogInitWithPageFormat(PMPrintSettings printSettings, PMPageFormat constPageFormat, PMDialog *newDialog)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPrintDialogInit(session, printSettings, constPageFormat, newDialog);
	PMRelease(session);
	return status;
}

OSStatus PMPrintDialogMain(PMPrintSettings printSettings, PMPageFormat constPageFormat, Boolean *accepted, PMPrintDialogInitUPP myInitProc)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPrintDialogMain(session, printSettings, constPageFormat, accepted, myInitProc);
	PMRelease(session);
	return status;
}

OSStatus PMPageSetupDialogMain(PMPageFormat pageFormat, Boolean *accepted, PMPageSetupDialogInitUPP myInitProc)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPageSetupDialogMain(session, pageFormat, accepted, myInitProc);
	PMRelease(session);
	return status;
}

OSStatus PMGetDialogPtr(PMDialog pmDialog, DialogRef *theDialog)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	if (!theDialog)
		return kPMInvalidParameter;
	*theDialog = dialog->dialog;
	return noErr;
}

OSStatus PMGetModalFilterProc(PMDialog pmDialog, ModalFilterUPP *filterProc)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	if (!filterProc)
		return kPMInvalidParameter;
	*filterProc = dialog->filter;
	return noErr;
}

OSStatus PMSetModalFilterProc(PMDialog pmDialog, ModalFilterUPP filterProc)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	dialog->filter = filterProc;
	return noErr;
}

OSStatus PMGetItemProc(PMDialog pmDialog, PMItemUPP *itemProc)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	if (!itemProc)
		return kPMInvalidParameter;
	*itemProc = dialog->item;
	return noErr;
}

OSStatus PMSetItemProc(PMDialog pmDialog, PMItemUPP itemProc)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	dialog->item = itemProc;
	return noErr;
}

OSStatus PMGetDialogAccepted(PMDialog pmDialog, Boolean *process)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	if (!process)
		return kPMInvalidParameter;
	*process = dialog->accepted;
	return noErr;
}

OSStatus PMSetDialogAccepted(PMDialog pmDialog, Boolean process)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	dialog->accepted = process;
	return noErr;
}

OSStatus PMGetDialogDone(PMDialog pmDialog, Boolean *done)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	if (!done)
		return kPMInvalidParameter;
	*done = dialog->done;
	return noErr;
}

OSStatus PMSetDialogDone(PMDialog pmDialog, Boolean done)
{
	PMDialog dialog = findDialog(pmDialog);
	if (!dialog)
		return kPMInvalidObject;
	dialog->done = done;
	return noErr;
}
#endif
