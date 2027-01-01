/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "PMInternal.h"
#include <CarbonCore/MixedModeCallable.h>
#include <pthread.h>

static pthread_mutex_t gLegacyLock = PTHREAD_MUTEX_INITIALIZER;
static PMPrintSession gLegacySession;

PMPrintSession _PMCopyLegacySession(void)
{
	pthread_mutex_lock(&gLegacyLock);
	PMPrintSession session = gLegacySession;
	if (session)
		PMRetain(session);
	pthread_mutex_unlock(&gLegacyLock);
	return session;
}

// GUESS: a second PMBegin is out of scope while the implicit session is active, so it cannot replace the original session.
OSStatus PMBegin(void)
{
	pthread_mutex_lock(&gLegacyLock);
	OSStatus status = gLegacySession ? kPMOutOfScope : PMCreateSession(&gLegacySession);
	pthread_mutex_unlock(&gLegacyLock);
	return status;
}

OSStatus PMEnd(void)
{
	pthread_mutex_lock(&gLegacyLock);
	PMPrintSession session = gLegacySession;
	gLegacySession = NULL;
	pthread_mutex_unlock(&gLegacyLock);
	return session ? PMRelease(session) : kPMOutOfScope;
}

OSStatus PMError(void)
{
	pthread_mutex_lock(&gLegacyLock);
	OSStatus status = gLegacySession ? PMSessionError(gLegacySession) : kPMOutOfScope;
	pthread_mutex_unlock(&gLegacyLock);
	return status;
}

OSStatus PMSetError(OSStatus printError)
{
	pthread_mutex_lock(&gLegacyLock);
	struct __PMPrintSession* session = PMAsSession(gLegacySession);
	if (session)
		session->error = printError;
	pthread_mutex_unlock(&gLegacyLock);
	return session ? noErr : kPMOutOfScope;
}

OSStatus PMNewPageFormat(PMPageFormat* pageFormat)
{
	return PMCreatePageFormat(pageFormat);
}

OSStatus PMDisposePageFormat(PMPageFormat pageFormat)
{
	return PMAsPageFormat(pageFormat) ? PMRelease(pageFormat) : kPMInvalidPageFormat;
}

OSStatus PMDefaultPageFormat(PMPageFormat pageFormat)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionDefaultPageFormat(session, pageFormat);
	PMRelease(session);
	return status;
}

OSStatus PMValidatePageFormat(PMPageFormat pageFormat, Boolean* result)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionValidatePageFormat(session, pageFormat, result);
	PMRelease(session);
	return status;
}

OSStatus PMNewPrintSettings(PMPrintSettings* printSettings)
{
	return PMCreatePrintSettings(printSettings);
}

OSStatus PMDisposePrintSettings(PMPrintSettings printSettings)
{
	return PMAsSettings(printSettings) ? PMRelease(printSettings) : kPMInvalidPrintSettings;
}

OSStatus PMDefaultPrintSettings(PMPrintSettings printSettings)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionDefaultPrintSettings(session, printSettings);
	PMRelease(session);
	return status;
}

OSStatus PMValidatePrintSettings(PMPrintSettings printSettings, Boolean* result)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionValidatePrintSettings(session, printSettings, result);
	PMRelease(session);
	return status;
}

PMIdleUPP NewPMIdleUPP(PMIdleProcPtr userRoutine)
{
	return userRoutine;
}

void DisposePMIdleUPP(PMIdleUPP userUPP)
{
}

void InvokePMIdleUPP(PMIdleUPP userUPP)
{
	_MixedModeCallableProc(userUPP)();
}

OSStatus PMGetJobNameCFString(PMPrintSettings printSettings, CFStringRef* name)
{
	return PMPrintSettingsGetJobName(printSettings, name);
}

OSStatus PMGetJobName(PMPrintSettings printSettings, StringPtr name)
{
	if (!name)
		return kPMInvalidParameter;
	CFStringRef string;
	OSStatus status = PMGetJobNameCFString(printSettings, &string);
	if (status != noErr)
		return status;
	if (!string)
		name[0] = 0;
	else if (!CFStringGetPascalString(string, name, 256, CFStringGetSystemEncoding()))
		return kPMValueOutOfRange;
	return noErr;
}

OSStatus PMGetDestination(PMPrintSettings printSettings, PMDestinationType* destType, CFURLRef* fileURL)
{
	struct __PMPrintSettings* settings = PMAsSettings(printSettings);
	if (!settings)
		return kPMInvalidPrintSettings;
	if (!destType)
		return kPMInvalidParameter;
	*destType = settings->destination ? settings->destination : kPMDestinationPrinter;
	if (fileURL)
		*fileURL = *destType == kPMDestinationFile ? settings->destinationURL : NULL;
	return noErr;
}

OSStatus PMGetPhysicalPaperSize(PMPageFormat pageFormat, PMRect* paperSize)
{
	return PMGetUnadjustedPaperRect(pageFormat, paperSize);
}

OSStatus PMGetPhysicalPageSize(PMPageFormat pageFormat, PMRect* pageSize)
{
	return PMGetUnadjustedPageRect(pageFormat, pageSize);
}

OSStatus PMSessionIsDocumentFormatSupported(PMPrintSession printSession, CFStringRef docFormat, Boolean* supported)
{
	if (!PMAsSession(printSession))
		return kPMInvalidPrintSession;
	if (!docFormat || !supported)
		return kPMInvalidParameter;
	*supported = CFEqual(docFormat, kPMDocumentFormatPDF);
	return noErr;
}

OSStatus PMSessionGetDocumentFormatGeneration(PMPrintSession printSession, CFArrayRef* docFormats)
{
	return PMSessionCopyOutputFormatList(printSession, kPMDestinationFile, docFormats);
}

OSStatus PMSessionGetDocumentFormatSupported(PMPrintSession printSession, CFArrayRef* docFormats, UInt32 limit)
{
	if (!PMAsSession(printSession))
		return kPMInvalidPrintSession;
	if (!docFormats)
		return kPMInvalidParameter;
	if (limit)
		return PMSessionGetDocumentFormatGeneration(printSession, docFormats);
	*docFormats = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	return *docFormats ? noErr : memFullErr;
}

OSStatus PMSessionSetCurrentPrinter(PMPrintSession session, CFStringRef printerName)
{
	if (!PMAsSession(session))
		return kPMInvalidPrintSession;
	if (!printerName)
		return kPMInvalidParameter;
	// There are no print queues.
	return kPMNoSuchEntry;
}

OSStatus PMIsPostScriptDriver(Boolean* isPostScript)
{
	if (!isPostScript)
		return kPMInvalidParameter;
	*isPostScript = false;
	return noErr;
}

OSStatus PMGetPrinterResolutionCount(UInt32* count)
{
	if (!count)
		return kPMInvalidParameter;
	// The generic printer reports no hardware resolutions.
	*count = 0;
	return noErr;
}

OSStatus PMGetPrinterResolution(PMTag tag, PMResolution* res)
{
	return PMPrinterGetPrinterResolution(PMGenericPrinter(), tag, res);
}

OSStatus PMGetIndexedPrinterResolution(UInt32 index, PMResolution* res)
{
	return !res || !index ? kPMInvalidParameter : kPMNoSuchEntry;
}

OSStatus PMPrinterGetDescriptionURL(PMPrinter printer, CFStringRef descriptionType, CFURLRef* fileURL)
{
	if (!printer || CFGetTypeID(printer) != PMPrinterTypeID())
		return kPMInvalidPrinter;
	if (!descriptionType || !fileURL)
		return kPMInvalidParameter;
	// The generic printer has no installed driver description.
	return kPMNoSuchEntry;
}

OSStatus PMPrinterGetDeviceURI(PMPrinter printer, CFURLRef* deviceURI)
{
	if (!printer || CFGetTypeID(printer) != PMPrinterTypeID())
		return kPMInvalidPrinter;
	if (!deviceURI)
		return kPMInvalidParameter;
	// The generic printer has no physical endpoint.
	return kPMNoSuchEntry;
}

// There is no PostScript printer or pass-through path in the PDF backend.
OSStatus PMSessionPostScriptBegin(PMPrintSession printSession)
{
	return PMAsSession(printSession) ? kPMNotImplemented : kPMInvalidPrintSession;
}

OSStatus PMSessionPostScriptEnd(PMPrintSession printSession)
{
	return PMSessionPostScriptBegin(printSession);
}

OSStatus PMSessionPostScriptHandle(PMPrintSession printSession, Handle psHandle)
{
	return psHandle ? PMSessionPostScriptBegin(printSession) : kPMInvalidParameter;
}

OSStatus PMSessionPostScriptData(PMPrintSession printSession, Ptr psPtr, Size len)
{
	return psPtr && len >= 0 ? PMSessionPostScriptBegin(printSession) : kPMInvalidParameter;
}

OSStatus PMSessionPostScriptFile(PMPrintSession printSession, FSSpec* psFile)
{
	return psFile ? PMSessionPostScriptBegin(printSession) : kPMInvalidParameter;
}

OSStatus PMSessionSetPSInjectionData(PMPrintSession printSession, PMPrintSettings printSettings, CFArrayRef injectionDictArray)
{
	if (!PMAsSession(printSession))
		return kPMInvalidPrintSession;
	if (!PMAsSettings(printSettings))
		return kPMInvalidPrintSettings;
	return kPMNotImplemented;
}

OSStatus PMPostScriptBegin(void)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionPostScriptBegin(session);
	PMRelease(session);
	return status;
}

OSStatus PMPostScriptEnd(void)
{
	return PMPostScriptBegin();
}

OSStatus PMPostScriptHandle(Handle psHandle)
{
	return psHandle ? PMPostScriptBegin() : kPMInvalidParameter;
}

OSStatus PMPostScriptData(Ptr psPtr, Size len)
{
	return psPtr && len >= 0 ? PMPostScriptBegin() : kPMInvalidParameter;
}

OSStatus PMPostScriptFile(FSSpec* psFile)
{
	return psFile ? PMPostScriptBegin() : kPMInvalidParameter;
}

OSStatus PMSetIdleProc(PMIdleUPP idleProc)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionSetIdleProc(session, idleProc);
	PMRelease(session);
	return status;
}

OSStatus PMGeneral(Ptr pData)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionGeneral(session, pData);
	PMRelease(session);
	return status;
}

OSStatus PMConvertOldPrintRecord(Handle printRecordHandle, PMPrintSettings *printSettings, PMPageFormat *pageFormat)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionConvertOldPrintRecord(session, printRecordHandle, printSettings, pageFormat);
	PMRelease(session);
	return status;
}

OSStatus PMMakeOldPrintRecord(PMPrintSettings printSettings, PMPageFormat pageFormat, Handle *printRecordHandle)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionMakeOldPrintRecord(session, printSettings, pageFormat, printRecordHandle);
	PMRelease(session);
	return status;
}

OSStatus PMEnableColorSync(void)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionEnableColorSync(session);
	PMRelease(session);
	return status;
}

OSStatus PMDisableColorSync(void)
{
	PMPrintSession session = _PMCopyLegacySession();
	if (!session)
		return kPMOutOfScope;
	OSStatus status = PMSessionDisableColorSync(session);
	PMRelease(session);
	return status;
}

// There is no printer driver associated with the PDF destination.
OSStatus PMGetLanguageInfo(PMLanguageInfo *info)
{
	return info ? kPMNoDefaultPrinter : kPMInvalidParameter;
}

OSStatus PMGetDriverCreator(OSType *creator)
{
	return creator ? kPMNoDefaultPrinter : kPMInvalidParameter;
}

OSStatus PMGetDriverReleaseInfo(VersRec *release)
{
	return release ? kPMNoDefaultPrinter : kPMInvalidParameter;
}
#endif
