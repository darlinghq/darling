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


#ifndef _SecurityHI_URLAccess_H_
#define _SecurityHI_URLAccess_H_

// The URL Access Manager (deprecated in Mac OS X 10.4; declarations from its reference documentation)
#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueURLReference* URLReference;
typedef UInt32 URLOpenFlags;
typedef UInt32 URLState;
typedef UInt32 URLEvent;
typedef UInt32 URLEventMask;

enum {
	kURLReplaceExistingFlag = 1 << 0,
	kURLBinHexFileFlag = 1 << 1,
	kURLExpandFileFlag = 1 << 2,
	kURLDisplayProgressFlag = 1 << 3,
	kURLDisplayAuthFlag = 1 << 4,
	kURLUploadFlag = 1 << 5,
	kURLIsDirectoryHintFlag = 1 << 6,
	kURLDoNotTryAnonymousFlag = 1 << 7,
	kURLDirectoryListingFlag = 1 << 8,
	kURLExpandAndVerifyFlag = 1 << 9,
	kURLNoAutoRedirectFlag = 1 << 10,
	kURLDebinhexOnlyFlag = 1 << 11,
	kURLDoNotDeleteOnErrorFlag = 1 << 12,
	kURLResumeDownloadFlag = 1 << 13
};

#if !__LP64__
#pragma pack(push, 2)
#endif
struct URLCallbackInfo {
	UInt32 version;
	URLReference urlRef;
	const char* property;
	UInt32 currentSize;
	struct EventRecord* systemEvent;
};
typedef struct URLCallbackInfo URLCallbackInfo;
#if !__LP64__
#pragma pack(pop)
#endif

#if !__LP64__
enum { kURLNullState = 0 };
#define kURLURL "URLString"
#define kURLResourceSize "URLResourceSize"
#define kURLLastModifiedTime "URLLastModifiedTime"
#define kURLMIMEType "URLMIMEType"
#define kURLFileType "URLFileType"
#define kURLFileCreator "URLFileCreator"
#define kURLCharacterSet "URLCharacterSet"
#define kURLResourceName "URLResourceName"
#define kURLHost "URLHost"
#define kURLAuthType "URLAuthType"
#define kURLUserName "URLUserName"
#define kURLPassword "URLPassword"
#define kURLStatusString "URLStatusString"
#define kURLIsSecure "URLIsSecure"
#define kURLCertificate "URLCertificate"
#define kURLTotalItems "URLTotalItems"
#define kURLConnectTimeout "URLConnectTimeout"
#define kURLHTTPRequestMethod "URLHTTPRequestMethod"
#define kURLHTTPRequestHeader "URLHTTPRequestHeader"
#define kURLHTTPRequestBody "URLHTTPRequestBody"
#define kURLHTTPRespHeader "URLHTTPRespHeader"
#define kURLHTTPUserAgent "URLHTTPUserAgent"
#define kURLHTTPRedirectedURL "URLHTTPRedirectedURL"
#define kURLSSLCipherSuite "URLSSLCipherSuite"
#endif

typedef OSStatus (*URLNotifyProcPtr)(void* userContext, URLEvent event, URLCallbackInfo* callbackInfo);
typedef OSStatus (*URLSystemEventProcPtr)(void* userContext, struct EventRecord* event);
typedef URLNotifyProcPtr URLNotifyUPP;
typedef URLSystemEventProcPtr URLSystemEventUPP;

URLNotifyUPP NewURLNotifyUPP(URLNotifyProcPtr userRoutine);
void DisposeURLNotifyUPP(URLNotifyUPP userUPP);
OSStatus InvokeURLNotifyUPP(void* userContext, URLEvent event, URLCallbackInfo* callbackInfo, URLNotifyUPP userUPP);
URLSystemEventUPP NewURLSystemEventUPP(URLSystemEventProcPtr userRoutine);
void DisposeURLSystemEventUPP(URLSystemEventUPP userUPP);
OSStatus InvokeURLSystemEventUPP(void* userContext, struct EventRecord* event, URLSystemEventUPP userUPP);

OSStatus URLNewReference(const char* url, URLReference* urlRef);
OSStatus URLDisposeReference(URLReference urlRef);
OSStatus URLSetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize);
OSStatus URLGetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize);
#if !__LP64__
OSStatus URLGetPropertySize(URLReference urlRef, const char* property, Size* propertySize);
#endif
OSStatus URLOpen(URLReference urlRef, FSSpec* fileSpec, URLOpenFlags openFlags, URLNotifyUPP notifyProc,
	URLEventMask eventRegister, void* userContext);
OSStatus URLAbort(URLReference urlRef);
OSStatus URLDownload(URLReference urlRef, FSSpec* destination, Handle destinationHandle, URLOpenFlags openFlags,
	URLSystemEventUPP eventProc, void* userContext);
OSStatus URLUpload(URLReference urlRef, const FSSpec* source, URLOpenFlags openFlags, URLSystemEventUPP eventProc,
	void* userContext);
OSStatus URLSimpleDownload(const char* url, FSSpec* destination, Handle destinationHandle, URLOpenFlags openFlags,
	URLSystemEventUPP eventProc, void* userContext);
OSStatus URLSimpleUpload(const char* url, const FSSpec* source, URLOpenFlags openFlags, URLSystemEventUPP eventProc,
	void* userContext);
OSStatus URLGetDataAvailable(URLReference urlRef, Size* dataSize);
OSStatus URLGetBuffer(URLReference urlRef, void** buffer, Size* bufferSize);
OSStatus URLReleaseBuffer(URLReference urlRef, void* buffer);
OSStatus URLGetCurrentState(URLReference urlRef, URLState* state);
OSStatus URLGetError(URLReference urlRef, OSStatus* urlError);
OSStatus URLIdle(void);
OSStatus URLGetURLAccessVersion(UInt32* returnVers);
OSStatus URLGetFileInfo(StringPtr fName, OSType* fType, OSType* fCreator);

#ifdef __cplusplus
}
#endif

#endif
