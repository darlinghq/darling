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
// QUIRK: Transfers report paramErr on macOS 10.14.4 i386, where the service is gone.
// Evidence: tier 2 black-box calls. Test: tests/src/carbon_url_access.c.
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

#if !__LP64__
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
	urlString, resourceSize, lastModified, mimeType, fileType, fileCreator, characterSet,
	resourceName, host, authType, userName, password, statusString, isSecure, certificate,
	totalItems, connectTimeout, requestMethod, requestHeader, requestBody, responseHeader,
	userAgent, redirectedURL, cipherSuite, propertyCount
};

static const char* const names[] = {
	kURLURL, kURLResourceSize, kURLLastModifiedTime, kURLMIMEType, kURLFileType, kURLFileCreator,
	kURLCharacterSet, kURLResourceName, kURLHost, kURLAuthType, kURLUserName, kURLPassword,
	kURLStatusString, kURLIsSecure, kURLCertificate, kURLTotalItems, kURLConnectTimeout,
	kURLHTTPRequestMethod, kURLHTTPRequestHeader, kURLHTTPRequestBody, kURLHTTPRespHeader,
	kURLHTTPUserAgent, kURLHTTPRedirectedURL, kURLSSLCipherSuite
};

struct OpaqueURLReference {
	URLReference next;
	CFURLRef url;
	CFDataRef properties[propertyCount];
	char* secret;
	Size secretSize;
	Boolean secure;
};

static pthread_mutex_t urlLock = PTHREAD_MUTEX_INITIALIZER;
static URLReference urls;

static URLReference* findURL(URLReference ref)
{
	URLReference* slot = &urls;
	while (*slot && *slot != ref)
		slot = &(*slot)->next;
	return slot;
}

static void clearPassword(URLReference ref)
{
	volatile char* bytes = ref->secret;
	for (Size i = 0; i < ref->secretSize; ++i)
		bytes[i] = 0;
	free(ref->secret);
}

OSStatus URLNewReference(const char* url, URLReference* urlRef)
{
	if (!urlRef)
		return paramErr;
	*urlRef = NULL;
	if (!url || !*url)
		return paramErr;
	CFURLRef parsed = CFURLCreateWithBytes(NULL, (const UInt8*) url, strlen(url), kCFStringEncodingUTF8, NULL);
	if (!parsed)
		return kURLInvalidURLError;
	CFStringRef scheme = CFURLCopyScheme(parsed);
	if (!scheme) {
		CFRelease(parsed);
		return kURLInvalidURLError;
	}
	Boolean secure = CFStringCompare(scheme, CFSTR("https"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	Boolean supported = secure || CFStringCompare(scheme, CFSTR("http"), kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
		CFStringCompare(scheme, CFSTR("ftp"), kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
		CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	CFRelease(scheme);
	if (!supported) {
		CFRelease(parsed);
		return kURLUnsupportedSchemeError;
	}
	URLReference ref = calloc(1, sizeof(*ref));
	if (!ref) {
		CFRelease(parsed);
		return memFullErr;
	}
	ref->url = parsed;
	ref->secure = secure;
	pthread_mutex_lock(&urlLock);
	ref->next = urls;
	urls = ref;
	pthread_mutex_unlock(&urlLock);
	*urlRef = ref;
	return noErr;
}

OSStatus URLDisposeReference(URLReference urlRef)
{
	pthread_mutex_lock(&urlLock);
	URLReference* slot = findURL(urlRef);
	URLReference ref = *slot;
	if (ref)
		*slot = ref->next;
	pthread_mutex_unlock(&urlLock);
	if (!ref)
		return kURLInvalidURLReferenceError;

	for (int i = 0; i < propertyCount; ++i)
		if (ref->properties[i])
			CFRelease(ref->properties[i]);
	clearPassword(ref);
	CFRelease(ref->url);
	free(ref);
	return noErr;
}

static int propertyIndex(const char* property)
{
	for (int i = 0; i < propertyCount; ++i)
		if (strcmp(property, names[i]) == 0)
			return i;
	return -1;
}

static CFDataRef stringValue(CFStringRef string)
{
	if (!string)
		return NULL;
	CFIndex length = CFStringGetLength(string);
	CFIndex capacity = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8);
	if (capacity < 0 || capacity >= LONG_MAX)
		return NULL;
	char* bytes = malloc(capacity + 1);
	if (!bytes)
		return NULL;
	// GUESS: Property strings are C strings, with the terminator part of the size.
	CFDataRef value = CFStringGetCString(string, bytes, capacity + 1, kCFStringEncodingUTF8) ?
		CFDataCreate(NULL, (const UInt8*) bytes, strlen(bytes) + 1) : NULL;
	free(bytes);
	return value;
}

static CFDataRef copyProperty(URLReference ref, int index)
{
	CFDataRef value = ref->properties[index];
	if (value)
		return CFRetain(value);
	if (index == urlString)
		return stringValue(CFURLGetString(ref->url));
	if (index == isSecure)
		return CFDataCreate(NULL, &ref->secure, sizeof(ref->secure));
	if (index == resourceSize) {
		UInt8 bytes[PATH_MAX];
		struct stat info;
		CFStringRef scheme = CFURLCopyScheme(ref->url);
		Boolean file = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
		if (scheme)
			CFRelease(scheme);
		if (file && CFURLGetFileSystemRepresentation(ref->url, true, bytes, sizeof(bytes)) &&
			stat((const char*) bytes, &info) == 0 && S_ISREG(info.st_mode) &&
			info.st_size >= 0 && info.st_size <= UINT32_MAX) {
			UInt32 length = info.st_size;
			return CFDataCreate(NULL, (const UInt8*) &length, sizeof(length));
		}
	}
	CFStringRef string = index == host ? CFURLCopyHostName(ref->url) :
		index == resourceName ? CFURLCopyLastPathComponent(ref->url) : NULL;
	value = stringValue(string);
	if (string)
		CFRelease(string);
	return value;
}

static OSStatus getProperty(URLReference urlRef, const char* property, void* buffer, Size capacity, Size* size)
{
	if (size)
		*size = 0;
	pthread_mutex_lock(&urlLock);
	URLReference ref = *findURL(urlRef);
	if (!ref || !property) {
		pthread_mutex_unlock(&urlLock);
		return ref ? paramErr : kURLInvalidURLReferenceError;
	}
	int index = propertyIndex(property);
	CFDataRef value = index < 0 ? NULL : copyProperty(ref, index);
	pthread_mutex_unlock(&urlLock);
	if (index < 0)
		return kURLUnknownPropertyError;
	if (!value)
		return kURLPropertyNotYetKnownError;
	CFIndex length = CFDataGetLength(value);
	OSStatus status = noErr;
	if (size)
		*size = length;
	else if (capacity < length)
		status = kURLPropertyBufferTooSmallError;
	else if (length)
		memcpy(buffer, CFDataGetBytePtr(value), length);
	CFRelease(value);
	return status;
}

OSStatus URLGetPropertySize(URLReference urlRef, const char* property, Size* propertySize)
{
	return propertySize ? getProperty(urlRef, property, NULL, 0, propertySize) : paramErr;
}

OSStatus URLGetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize)
{
	if (!propertyBuffer || bufferSize < 0)
		return paramErr;
	return getProperty(urlRef, property, propertyBuffer, bufferSize, NULL);
}

OSStatus URLSetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize)
{
	if (!property || bufferSize < 0 || (bufferSize && !propertyBuffer))
		return paramErr;
	int index = propertyIndex(property);
	pthread_mutex_lock(&urlLock);
	URLReference ref = *findURL(urlRef);
	OSStatus status = noErr;
	if (!ref)
		status = kURLInvalidURLReferenceError;
	else if (index < 0)
		status = kURLUnknownPropertyError;
	else if (index == password) {
		char* secret = bufferSize ? malloc(bufferSize) : NULL;
		if (bufferSize && !secret)
			status = memFullErr;
		else {
			if (bufferSize)
				memcpy(secret, propertyBuffer, bufferSize);
			clearPassword(ref);
			ref->secret = secret;
			ref->secretSize = bufferSize;
		}
	} else if (index == userName || index == authType || index == connectTimeout ||
		index == requestMethod || index == requestHeader || index == requestBody || index == userAgent) {
		if (index == connectTimeout && bufferSize != sizeof(UInt32))
			status = paramErr;
		else {
			CFDataRef value = CFDataCreate(NULL, propertyBuffer, bufferSize);
			if (!value)
				status = memFullErr;
			else {
				if (ref->properties[index])
					CFRelease(ref->properties[index]);
				ref->properties[index] = value;
			}
		}
	} else
		status = kURLUnsettablePropertyError;
	pthread_mutex_unlock(&urlLock);
	return status;
}

#else
OSStatus URLNewReference(const char* url, URLReference* urlRef) { return paramErr; }
OSStatus URLDisposeReference(URLReference urlRef) { return paramErr; }
OSStatus URLSetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize) { return paramErr; }
OSStatus URLGetProperty(URLReference urlRef, const char* property, void* propertyBuffer, Size bufferSize) { return paramErr; }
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
