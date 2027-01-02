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

#ifndef _PrintCore_PMCore_H_
#define _PrintCore_PMCore_H_

#include <CoreGraphics/CoreGraphics.h>
#include <PrintCore/PMDefinitions.h>
#include <PrintCore/PMErrors.h>

#ifdef __cplusplus
extern "C" {
#endif

// Printing objects are reference counted
OSStatus PMRetain(PMObject object);
OSStatus PMRelease(PMObject object);

// Sessions
OSStatus PMCreateSession(PMPrintSession* printSession);
OSStatus PMSessionError(PMPrintSession printSession);

// The data that a layer above keeps in a session
OSStatus PMSessionSetDataInSession(PMPrintSession printSession, CFStringRef key, CFTypeRef data);
OSStatus PMSessionGetDataFromSession(PMPrintSession printSession, CFStringRef key, CFTypeRef* data);

OSStatus PMSessionBeginCGDocumentNoDialog(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat);
OSStatus PMSessionEndDocumentNoDialog(PMPrintSession printSession);
OSStatus PMSessionBeginPageNoDialog(PMPrintSession printSession, PMPageFormat pageFormat, const PMRect* pageFrame);
OSStatus PMSessionEndPageNoDialog(PMPrintSession printSession);
OSStatus PMSessionGetCGGraphicsContext(PMPrintSession printSession, CGContextRef* context);

OSStatus PMSessionGetDestinationType(PMPrintSession printSession, PMPrintSettings printSettings, PMDestinationType* destTypeP);
OSStatus PMSessionSetDestination(PMPrintSession printSession, PMPrintSettings printSettings, PMDestinationType destType, CFStringRef destFormat, CFURLRef destLocation);
OSStatus PMSessionCopyDestinationFormat(PMPrintSession printSession, PMPrintSettings printSettings, CFStringRef* destFormatP);
OSStatus PMSessionCopyDestinationLocation(PMPrintSession printSession, PMPrintSettings printSettings, CFURLRef* destLocationP);
OSStatus PMSessionCopyOutputFormatList(PMPrintSession printSession, PMDestinationType destType, CFArrayRef* documentFormatP);

// The graphics context a session hands to the application, as the formats of the document it makes
OSStatus PMSessionSetDocumentFormatGeneration(PMPrintSession printSession, CFStringRef docFormat, CFArrayRef graphicsContextTypes, CFTypeRef options);
OSStatus PMSessionGetGraphicsContext(PMPrintSession printSession, CFStringRef graphicsContextType, void** graphicsContext);

// Printers: there is the generic printer, which has the standard papers, and no print queue
OSStatus PMSessionGetCurrentPrinter(PMPrintSession printSession, PMPrinter* currentPrinter);
OSStatus PMSessionCreatePrinterList(PMPrintSession printSession, CFArrayRef* printerList, CFIndex* currentIndex, PMPrinter* currentPrinter);
OSStatus PMSessionCreatePageFormatList(PMPrintSession printSession, PMPrinter printer, CFArrayRef* pageFormatList);
CFStringRef PMPrinterGetName(PMPrinter printer);
CFStringRef PMPrinterGetID(PMPrinter printer);
Boolean PMPrinterIsDefault(PMPrinter printer);
OSStatus PMPrinterCopyPrinterUUID(PMPrinter printer, CFStringRef* uuid);
OSStatus PMPrinterGetPaperList(PMPrinter printer, CFArrayRef* paperList);
#ifndef __LP64__
OSStatus PMPrinterGetPrinterResolution(PMPrinter printer, PMTag tag, PMResolution* res);
#endif

// Papers
OSStatus PMPaperCreateCustom(PMPrinter printer, CFStringRef customPaperID, CFStringRef customPaperName, double width, double height, const PMPaperMargins* margins, PMPaper* paperP);
OSStatus PMPaperGetID(PMPaper paper, CFStringRef* paperID);
OSStatus PMPaperGetPPDPaperName(PMPaper paper, CFStringRef* ppdPaperName);
OSStatus PMPaperGetPrinterID(PMPaper paper, CFStringRef* printerID);
OSStatus PMPaperGetWidth(PMPaper paper, double* paperWidth);
OSStatus PMPaperGetHeight(PMPaper paper, double* paperHeight);
OSStatus PMPaperGetMargins(PMPaper paper, PMPaperMargins* paperMargins);
Boolean PMPaperIsCustom(PMPaper paper);
OSStatus PMPaperCreateLocalizedName(PMPaper paper, PMPrinter printer, CFStringRef* paperName);

// Page formats
OSStatus PMCreatePageFormat(PMPageFormat* pageFormat);
OSStatus PMCreatePageFormatWithPMPaper(PMPageFormat* pageFormat, PMPaper paper);
OSStatus PMCopyPageFormat(PMPageFormat formatSrc, PMPageFormat formatDest);
OSStatus PMGetPageFormatPaper(PMPageFormat pageFormat, PMPaper* paper);
OSStatus PMSessionDefaultPageFormat(PMPrintSession printSession, PMPageFormat pageFormat);
OSStatus PMSessionValidatePageFormat(PMPrintSession printSession, PMPageFormat pageFormat, Boolean* changed);
OSStatus PMGetAdjustedPageRect(PMPageFormat pageFormat, PMRect* pageRect);
OSStatus PMGetAdjustedPaperRect(PMPageFormat pageFormat, PMRect* paperRect);
OSStatus PMGetUnadjustedPageRect(PMPageFormat pageFormat, PMRect* pageRect);
OSStatus PMGetUnadjustedPaperRect(PMPageFormat pageFormat, PMRect* paperRect);
OSStatus PMGetOrientation(PMPageFormat pageFormat, PMOrientation* orientation);
OSStatus PMSetOrientation(PMPageFormat pageFormat, PMOrientation orientation, Boolean lock);
OSStatus PMGetScale(PMPageFormat pageFormat, double* scale);
OSStatus PMSetScale(PMPageFormat pageFormat, double scale);
#ifndef __LP64__
OSStatus PMSetResolution(PMPageFormat pageFormat, const PMResolution* res);
OSStatus PMGetResolution(PMPageFormat pageFormat, PMResolution* res);
#endif
OSStatus PMSetPageFormatExtendedData(PMPageFormat pageFormat, OSType dataID, UInt32 size, void* extendedData);
OSStatus PMGetPageFormatExtendedData(PMPageFormat pageFormat, OSType dataID, UInt32* size, void* extendedData);
OSStatus PMPageFormatCreateDataRepresentation(PMPageFormat pageFormat, CFDataRef* data, PMDataFormat format);
OSStatus PMPageFormatCreateWithDataRepresentation(CFDataRef data, PMPageFormat* pageFormat);

#ifndef __LP64__
// The Memory Manager handle of the flattened page format, which an application keeps in its documents
OSStatus PMFlattenPageFormat(PMPageFormat pageFormat, Handle* flatFormat);
OSStatus PMUnflattenPageFormat(Handle flatFormat, PMPageFormat* pageFormat);
OSStatus PMFlattenPrintSettings(PMPrintSettings printSettings, Handle* flatSettings);
OSStatus PMUnflattenPrintSettings(Handle flatSettings, PMPrintSettings* printSettings);
#endif

// Print settings
OSStatus PMCreatePrintSettings(PMPrintSettings* printSettings);
OSStatus PMCopyPrintSettings(PMPrintSettings settingsSrc, PMPrintSettings settingsDest);
OSStatus PMSessionDefaultPrintSettings(PMPrintSession printSession, PMPrintSettings printSettings);
OSStatus PMSessionValidatePrintSettings(PMPrintSession printSession, PMPrintSettings printSettings, Boolean* changed);
OSStatus PMGetCopies(PMPrintSettings printSettings, UInt32* copies);
OSStatus PMSetCopies(PMPrintSettings printSettings, UInt32 copies, Boolean lock);
OSStatus PMGetFirstPage(PMPrintSettings printSettings, UInt32* first);
OSStatus PMSetFirstPage(PMPrintSettings printSettings, UInt32 first, Boolean lock);
OSStatus PMGetLastPage(PMPrintSettings printSettings, UInt32* last);
OSStatus PMSetLastPage(PMPrintSettings printSettings, UInt32 last, Boolean lock);
OSStatus PMGetPageRange(PMPrintSettings printSettings, UInt32* minPage, UInt32* maxPage);
OSStatus PMSetPageRange(PMPrintSettings printSettings, UInt32 minPage, UInt32 maxPage);
OSStatus PMGetCollate(PMPrintSettings printSettings, Boolean* collate);
OSStatus PMSetCollate(PMPrintSettings printSettings, Boolean collate);
OSStatus PMGetDuplex(PMPrintSettings printSettings, PMDuplexMode* duplexSetting);
OSStatus PMSetDuplex(PMPrintSettings printSettings, PMDuplexMode duplexSetting);
OSStatus PMPrintSettingsGetJobName(PMPrintSettings printSettings, CFStringRef* name);
OSStatus PMPrintSettingsSetJobName(PMPrintSettings printSettings, CFStringRef name);
OSStatus PMSetJobNameCFString(PMPrintSettings printSettings, CFStringRef name);
#ifndef __LP64__
OSStatus PMSetJobName(PMPrintSettings printSettings, StringPtr name);
#endif
OSStatus PMPrintSettingsSetValue(PMPrintSettings printSettings, CFStringRef key, CFTypeRef value, Boolean locked);
OSStatus PMPrintSettingsGetValue(PMPrintSettings printSettings, CFStringRef key, CFTypeRef* value);
OSStatus PMSetPrintSettingsExtendedData(PMPrintSettings printSettings, OSType dataID, UInt32 size, void* extendedData);
OSStatus PMGetPrintSettingsExtendedData(PMPrintSettings printSettings, OSType dataID, UInt32* size, void* extendedData);
OSStatus PMPrintSettingsCreateDataRepresentation(PMPrintSettings printSettings, CFDataRef* data, PMDataFormat format);
OSStatus PMPrintSettingsCreateWithDataRepresentation(CFDataRef data, PMPrintSettings* printSettings);

typedef struct OpaquePMServer *PMServer;
#define kPMServerLocal ((PMServer) NULL)

#ifndef __LP64__
typedef struct OpaquePMPrintContext *PMPrintContext;
typedef struct OpaqueGrafPtr *GrafPtr;
typedef struct CMProfileLocation CMProfileLocation;
typedef UInt16 PMColorMode;
enum { kPMBlackAndWhite = 1, kPMGray, kPMColor, kPMColorModeDuotone, kPMColorModeSpecialColor };
enum { kPMSourceProfile = 'srcp', kSizeOfTPrint = 120 };
typedef struct PMLanguageInfo {
	Str32 level, version, release;
} PMLanguageInfo;

typedef void (*PMIdleProcPtr)(void);
typedef PMIdleProcPtr PMIdleUPP;

OSStatus PMSessionBeginDocumentNoDialog(PMPrintSession printSession, PMPrintSettings printSettings, PMPageFormat pageFormat);
OSStatus PMGetDestination(PMPrintSettings printSettings, PMDestinationType *destType, CFURLRef *fileURL);
OSStatus PMPaperCreate(PMPrinter printer, CFStringRef id, CFStringRef name, double width, double height, const PMPaperMargins *margins, PMPaper *paperP);
PMIdleUPP NewPMIdleUPP(PMIdleProcPtr userRoutine);
void DisposePMIdleUPP(PMIdleUPP userUPP);
void InvokePMIdleUPP(PMIdleUPP userUPP);
OSStatus PMSessionSetCurrentPrinter(PMPrintSession session, CFStringRef printerName);
OSStatus PMSessionPostScriptBegin(PMPrintSession printSession);
OSStatus PMSessionPostScriptEnd(PMPrintSession printSession);
OSStatus PMSessionPostScriptHandle(PMPrintSession printSession, Handle psHandle);
OSStatus PMSessionPostScriptData(PMPrintSession printSession, Ptr psPtr, Size len);
OSStatus PMSessionPostScriptFile(PMPrintSession printSession, FSSpec *psFile);
OSStatus PMSessionSetPSInjectionData(PMPrintSession printSession, PMPrintSettings printSettings, CFArrayRef injectionDictArray);
OSStatus PMSessionGetDocumentFormatSupported(PMPrintSession printSession, CFArrayRef *docFormats, UInt32 limit);
OSStatus PMSessionGetDocumentFormatGeneration(PMPrintSession printSession, CFArrayRef *docFormats);
OSStatus PMSessionIsDocumentFormatSupported(PMPrintSession printSession, CFStringRef docFormat, Boolean *supported);
OSStatus PMBegin(void);
OSStatus PMEnd(void);
OSStatus PMNewPageFormat(PMPageFormat *pageFormat);
OSStatus PMDisposePageFormat(PMPageFormat pageFormat);
OSStatus PMDefaultPageFormat(PMPageFormat pageFormat);
OSStatus PMValidatePageFormat(PMPageFormat pageFormat, Boolean *result);
OSStatus PMNewPrintSettings(PMPrintSettings *printSettings);
OSStatus PMDisposePrintSettings(PMPrintSettings printSettings);
OSStatus PMDefaultPrintSettings(PMPrintSettings printSettings);
OSStatus PMValidatePrintSettings(PMPrintSettings printSettings, Boolean *result);
OSStatus PMIsPostScriptDriver(Boolean *isPostScript);
OSStatus PMGetPrinterResolutionCount(UInt32 *count);
OSStatus PMGetPrinterResolution(PMTag tag, PMResolution *res);
OSStatus PMGetIndexedPrinterResolution(UInt32 index, PMResolution *res);
OSStatus PMPostScriptBegin(void);
OSStatus PMPostScriptEnd(void);
OSStatus PMPostScriptHandle(Handle psHandle);
OSStatus PMPostScriptData(Ptr psPtr, Size len);
OSStatus PMPostScriptFile(FSSpec *psFile);
OSStatus PMError(void);
OSStatus PMSetError(OSStatus printError);
OSStatus PMGetJobNameCFString(PMPrintSettings printSettings, CFStringRef *name);
OSStatus PMGetJobName(PMPrintSettings printSettings, StringPtr name);
OSStatus PMGetPhysicalPaperSize(PMPageFormat pageFormat, PMRect *paperSize);
OSStatus PMGetPhysicalPageSize(PMPageFormat pageFormat, PMRect *pageSize);
OSStatus PMPrinterGetDescriptionURL(PMPrinter printer, CFStringRef descriptionType, CFURLRef *fileURL);
OSStatus PMPrinterGetDeviceURI(PMPrinter printer, CFURLRef *deviceURI);
OSStatus PMSessionEnableColorSync(PMPrintSession printSession);
OSStatus PMSessionDisableColorSync(PMPrintSession printSession);
OSStatus PMSetAdjustedPageRect(PMPageFormat pageFormat, const PMRect *pageRect);
OSStatus PMSetProfile(PMPrintSettings printSettings, PMTag tag, const CMProfileLocation *profile);
OSStatus PMSessionSetIdleProc(PMPrintSession printSession, PMIdleUPP idleProc);
OSStatus PMSessionGeneral(PMPrintSession printSession, Ptr pData);
OSStatus PMSessionConvertOldPrintRecord(PMPrintSession printSession, Handle printRecordHandle,
		PMPrintSettings *printSettings, PMPageFormat *pageFormat);
OSStatus PMSessionMakeOldPrintRecord(PMPrintSession printSession, PMPrintSettings printSettings,
		PMPageFormat pageFormat, Handle *printRecordHandle);
OSStatus PMSetIdleProc(PMIdleUPP idleProc);
OSStatus PMGetGrafPtr(PMPrintContext printContext, GrafPtr *grafPort);
OSStatus PMGeneral(Ptr pData);
OSStatus PMConvertOldPrintRecord(Handle printRecordHandle, PMPrintSettings *printSettings, PMPageFormat *pageFormat);
OSStatus PMMakeOldPrintRecord(PMPrintSettings printSettings, PMPageFormat pageFormat, Handle *printRecordHandle);
OSStatus PMGetLanguageInfo(PMLanguageInfo *info);
OSStatus PMGetDriverCreator(OSType *creator);
OSStatus PMGetDriverReleaseInfo(VersRec *release);
OSStatus PMEnableColorSync(void);
OSStatus PMDisableColorSync(void);
OSStatus PMSetUnadjustedPaperRect(PMPageFormat pageFormat, const PMRect *paperRect);
OSStatus PMSetPhysicalPaperSize(PMPageFormat pageFormat, const PMRect *paperSize);
OSStatus PMGetColorMode(PMPrintSettings printSettings, PMColorMode *colorMode);
OSStatus PMSetColorMode(PMPrintSettings printSettings, PMColorMode colorMode);

#ifdef DARLING
PMPrintSession _PMCopyLegacySession(void);
void _PMRunSessionIdleProc(PMPrintSession printSession);
#endif
#endif

#ifdef __cplusplus
}
#endif

#endif
