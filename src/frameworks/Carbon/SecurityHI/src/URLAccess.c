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


// The URL Access Manager (deprecated in Mac OS X 10.4).
//
// QUIRK: every call that works on a URL fails with paramErr and leaves its outputs alone: URL Access no
// longer transfers anything. Not documented. Evidence: black-box observation of the 32-bit API on macOS
// 10.14.4 i386 (tier 2): URLNewReference (with a file, ftp, unknown and empty URL and NULL), URLSimpleDownload
// (to a handle and to a file), URLSimpleUpload, URLDownload, URLUpload, URLOpen, URLDisposeReference and the
// other calls all answer -50. Test: tests/src/carbon_url_access.c (test_quirk_url_access_param_err)

#include <SecurityHI/URLAccess.h>

URLNotifyUPP NewURLNotifyUPP(URLNotifyProcPtr userRoutine) { return userRoutine; }
void DisposeURLNotifyUPP(URLNotifyUPP userUPP) {}

OSStatus InvokeURLNotifyUPP(void* userContext, URLEvent event, URLCallbackInfo* callbackInfo, URLNotifyUPP userUPP)
{
	return userUPP(userContext, event, callbackInfo);
}

URLSystemEventUPP NewURLSystemEventUPP(URLSystemEventProcPtr userRoutine) { return userRoutine; }
void DisposeURLSystemEventUPP(URLSystemEventUPP userUPP) {}

OSStatus InvokeURLSystemEventUPP(void* userContext, struct EventRecord* event, URLSystemEventUPP userUPP)
{
	return userUPP(userContext, event);
}

OSStatus URLNewReference(const char* url, URLReference* urlRef) { return paramErr; }
OSStatus URLDisposeReference(URLReference urlRef) { return paramErr; }
OSStatus URLSetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize) { return paramErr; }
OSStatus URLGetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize) { return paramErr; }
#if !__LP64__
OSStatus URLGetPropertySize(URLReference urlRef, const char* property, Size* propertySize)
{
	if (!urlRef)
		return kURLInvalidURLReferenceError;
	if (!property || !propertySize)
		return paramErr;
	// URL Access has no reference implementation in Darling.
	return kURLAccessNotAvailableError;
}

#endif
OSStatus URLOpen(URLReference urlRef, FSSpec* fileSpec, URLOpenFlags openFlags, URLNotifyUPP notifyProc,
	URLEventMask eventRegister, void* userContext) { return paramErr; }
OSStatus URLAbort(URLReference urlRef) { return paramErr; }
OSStatus URLDownload(URLReference urlRef, FSSpec* destination, Handle destinationHandle, URLOpenFlags openFlags,
	URLSystemEventUPP eventProc, void* userContext) { return paramErr; }
OSStatus URLUpload(URLReference urlRef, const FSSpec* source, URLOpenFlags openFlags, URLSystemEventUPP eventProc,
	void* userContext) { return paramErr; }
OSStatus URLSimpleDownload(const char* url, FSSpec* destination, Handle destinationHandle, URLOpenFlags openFlags,
	URLSystemEventUPP eventProc, void* userContext) { return paramErr; }
OSStatus URLSimpleUpload(const char* url, const FSSpec* source, URLOpenFlags openFlags, URLSystemEventUPP eventProc,
	void* userContext) { return paramErr; }
OSStatus URLGetDataAvailable(URLReference urlRef, Size* dataSize) { return paramErr; }
OSStatus URLGetBuffer(URLReference urlRef, void** buffer, Size* bufferSize) { return paramErr; }
OSStatus URLReleaseBuffer(URLReference urlRef, void* buffer) { return paramErr; }
OSStatus URLGetCurrentState(URLReference urlRef, URLState* state) { return paramErr; }
OSStatus URLGetError(URLReference urlRef, OSStatus* urlError) { return paramErr; }
OSStatus URLIdle(void) { return paramErr; }
OSStatus URLGetURLAccessVersion(UInt32* returnVers) { return paramErr; }
OSStatus URLGetFileInfo(StringPtr fName, OSType* fType, OSType* fCreator) { return paramErr; }
