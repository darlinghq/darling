/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "PMInternal.h"
#include <CarbonCore/MacMemory.h>
#include <limits.h>
#include <math.h>
#include <string.h>

// The fields of the 120-byte TPrint record described in Inside Macintosh.
enum {
	recordVersion = 0, infoDevice = 2, infoResolutionV = 4, infoResolutionH = 6, infoPage = 8,
	paperRect = 16, styleDevice = 24, stylePaperHeight = 26, stylePaperWidth = 28, pointInfo = 32,
	jobFirst = 62, jobLast = 64, jobCopies = 66, driverOrientation = 82, driverScale = 84
};

static UInt16 recordWord(const UInt8 *bytes, size_t offset, Boolean little)
{
	return little ? (UInt16) (bytes[offset + 1] << 8 | bytes[offset]) :
		(UInt16) (bytes[offset] << 8 | bytes[offset + 1]);
}

static void setWord(UInt8 *bytes, size_t offset, UInt16 value)
{
	bytes[offset] = (UInt8) (value >> 8);
	bytes[offset + 1] = (UInt8) value;
}

static PMRect readRect(const UInt8 *bytes, size_t offset, Boolean little)
{
	return (PMRect) {
		(SInt16) recordWord(bytes, offset, little), (SInt16) recordWord(bytes, offset + 2, little),
		(SInt16) recordWord(bytes, offset + 4, little), (SInt16) recordWord(bytes, offset + 6, little)
	};
}

static Boolean fitsRect(PMRect rect)
{
	return rect.top >= SHRT_MIN && rect.left >= SHRT_MIN && rect.bottom <= SHRT_MAX && rect.right <= SHRT_MAX &&
		rect.top < rect.bottom && rect.left < rect.right;
}

static void writeRect(UInt8 *bytes, size_t offset, PMRect rect)
{
	setWord(bytes, offset, (UInt16) (SInt16) lround(rect.top));
	setWord(bytes, offset + 2, (UInt16) (SInt16) lround(rect.left));
	setWord(bytes, offset + 4, (UInt16) (SInt16) lround(rect.bottom));
	setWord(bytes, offset + 6, (UInt16) (SInt16) lround(rect.right));
}

OSStatus PMSessionMakeOldPrintRecord(PMPrintSession printSession, PMPrintSettings printSettings,
		PMPageFormat pageFormat, Handle *printRecordHandle)
{
	if (printRecordHandle)
		*printRecordHandle = NULL;
	if (!PMAsSession(printSession))
		return kPMInvalidPrintSession;
	if (!PMAsSettings(printSettings))
		return kPMInvalidPrintSettings;
	struct __PMPageFormat *format = PMAsPageFormat(pageFormat);
	if (!format)
		return kPMInvalidPageFormat;
	if (!printRecordHandle)
		return kPMInvalidParameter;
	PMRect page, paper;
	OSStatus status = PMGetAdjustedPageRect(pageFormat, &page);
	if (status == noErr)
		status = PMGetAdjustedPaperRect(pageFormat, &paper);
	if (status != noErr)
		return status;
	if (!fitsRect(page) || !fitsRect(paper))
		return kPMValueOutOfRange;

	double width = format->paper->width, height = format->paper->height;
	if (format->hasUnadjustedPaper) {
		width = format->unadjustedPaper.right - format->unadjustedPaper.left;
		height = format->unadjustedPaper.bottom - format->unadjustedPaper.top;
	}
	double resolution = format->hasResolution ? format->appliedResolution : 72;
	double scale = format->appliedScale;
	if (!(width > 0 && width <= SHRT_MAX * 0.6 && height > 0 && height <= SHRT_MAX * 0.6 &&
			resolution > 0 && resolution <= SHRT_MAX && scale > 0 && scale <= SHRT_MAX))
		return kPMValueOutOfRange;

	UInt32 first = 1, last = 9999, copies = 1;
	if (PMGetFirstPage(printSettings, &first) != noErr)
		first = 1;
	if (PMGetLastPage(printSettings, &last) != noErr || last >= 9999)
		last = 9999;
	if (PMGetCopies(printSettings, &copies) != noErr)
		copies = 1;
	if (!first || first > last || copies > SHRT_MAX)
		return kPMValueOutOfRange;

	Handle handle = NewHandle(kSizeOfTPrint);
	if (!handle)
		return memFullErr;
	UInt8 bytes[kSizeOfTPrint] = {0};
	// GUESS: use the version and printX orientation/scale words understood by the classic printing bridge.
	setWord(bytes, recordVersion, 7);
	setWord(bytes, stylePaperHeight, (UInt16) lround(height / 0.6));
	setWord(bytes, stylePaperWidth, (UInt16) lround(width / 0.6));
	setWord(bytes, infoResolutionH, (UInt16) lround(resolution));
	setWord(bytes, infoResolutionV, (UInt16) lround(resolution));
	writeRect(bytes, infoPage, page);
	writeRect(bytes, paperRect, paper);
	memcpy(bytes + pointInfo, bytes + infoDevice, 14);
	setWord(bytes, jobFirst, (UInt16) first);
	setWord(bytes, jobLast, (UInt16) last);
	setWord(bytes, jobCopies, (UInt16) copies);
	setWord(bytes, driverOrientation, format->appliedOrientation == kPMLandscape || format->appliedOrientation == kPMReverseLandscape);
	setWord(bytes, driverScale, (UInt16) lround(scale));
	memcpy(*handle, bytes, sizeof(bytes));
	*printRecordHandle = handle;
	return noErr;
}

OSStatus PMSessionConvertOldPrintRecord(PMPrintSession printSession, Handle printRecordHandle,
		PMPrintSettings *printSettings, PMPageFormat *pageFormat)
{
	if (printSettings)
		*printSettings = NULL;
	if (pageFormat)
		*pageFormat = NULL;
	if (!PMAsSession(printSession))
		return kPMInvalidPrintSession;
	if (!printSettings || !pageFormat || !printRecordHandle)
		return kPMInvalidParameter;
	if (GetHandleSize(printRecordHandle) < kSizeOfTPrint || !*printRecordHandle)
		return kPMInvalidObject;
	UInt8 bytes[kSizeOfTPrint];
	SInt8 state = HGetState(printRecordHandle);
	HLock(printRecordHandle);
	memcpy(bytes, *printRecordHandle, sizeof(bytes));
	HSetState(printRecordHandle, state);

	// GUESS: recognize native little-endian records by the version word, as well as archived big-endian records.
	Boolean little = bytes[0] != 0 && bytes[1] == 0;
	PMRect page = readRect(bytes, infoPage, little), paper = readRect(bytes, paperRect, little);
	if (!fitsRect(page) || !fitsRect(paper))
		return kPMInvalidObject;
	double width = (SInt16) recordWord(bytes, stylePaperWidth, little) * 0.6;
	double height = (SInt16) recordWord(bytes, stylePaperHeight, little) * 0.6;
	double resolution = recordWord(bytes, infoResolutionH, little);
	double scale = recordWord(bytes, driverScale, little);
	PMOrientation orientation = recordWord(bytes, driverOrientation, little) == 1 ? kPMLandscape : kPMPortrait;
	if (resolution <= 0)
		resolution = 72;
	if (!scale || scale > 1000)
		scale = 100;
	if (width <= 0 || height <= 0) {
		width = (paper.right - paper.left) * 72 / resolution;
		height = (paper.bottom - paper.top) * 72 / resolution;
	}
	double factor = scale / 100 * 72 / resolution;
	PMPaperMargins margins = {
		fmax(0, (page.top - paper.top) * factor), fmax(0, (page.left - paper.left) * factor),
		fmax(0, (paper.bottom - page.bottom) * factor), fmax(0, (paper.right - page.right) * factor)
	};
	if (orientation == kPMLandscape)
		margins = (PMPaperMargins) { margins.left, margins.bottom, margins.right, margins.top };

	PMPaper paperObject = NULL;
	PMPageFormat format = NULL;
	PMPrintSettings settings = NULL;
	OSStatus status = PMPaperCreateCustom(NULL, CFSTR("legacy-paper"), CFSTR("Custom"), width, height, &margins, &paperObject);
	if (status == noErr)
		status = PMCreatePageFormatWithPMPaper(&format, paperObject);
	if (paperObject)
		PMRelease(paperObject);
	if (status == noErr)
		status = PMSetOrientation(format, orientation, false);
	if (status == noErr)
		status = PMSetScale(format, scale);
	if (status == noErr)
		status = PMSetResolution(format, &(PMResolution) { resolution, resolution });
	if (status == noErr)
		status = PMSessionValidatePageFormat(printSession, format, NULL);
	if (status == noErr)
		status = PMSetAdjustedPageRect(format, &page);
	if (status == noErr)
		status = PMCreatePrintSettings(&settings);
	if (status == noErr)
		status = PMSessionDefaultPrintSettings(printSession, settings);
	UInt16 first = recordWord(bytes, jobFirst, little), last = recordWord(bytes, jobLast, little);
	UInt16 copies = recordWord(bytes, jobCopies, little);
	if (status == noErr && first)
		status = PMSetFirstPage(settings, first, false);
	if (status == noErr && last && last < 9999)
		status = PMSetLastPage(settings, last, false);
	if (status == noErr && copies)
		status = PMSetCopies(settings, copies, false);
	if (status != noErr) {
		PMRelease(settings);
		PMRelease(format);
		return status;
	}
	*printSettings = settings;
	*pageFormat = format;
	return noErr;
}

OSStatus PMSessionGeneral(PMPrintSession printSession, Ptr pData)
{
	if (!PMAsSession(printSession))
		return kPMInvalidPrintSession;
	if (!pData)
		return kPMInvalidParameter;
	// PrGeneral selectors address a printer driver. The PDF destination has none.
	return kPMNotImplemented;
}
#endif
