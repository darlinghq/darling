/* Copyright (C) 2026 Lubos Dolezel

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

#include <OSServices/NSLCore.h>

#if !__LP64__

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Resources.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static NSLError nslError(OSStatus status)
{
	return (NSLError) { status, kNSLNoContext };
}

NSLMgrNotifyUPP NewNSLMgrNotifyUPP(NSLMgrNotifyProcPtr userRoutine) { return userRoutine; }
NSLClientNotifyUPP NewNSLClientNotifyUPP(NSLClientNotifyProcPtr userRoutine) { return userRoutine; }
void DisposeNSLMgrNotifyUPP(NSLMgrNotifyUPP userUPP) {}
void DisposeNSLClientNotifyUPP(NSLClientNotifyUPP userUPP) {}

void InvokeNSLMgrNotifyUPP(NSLPluginAsyncInfo* thePluginAsyncInfo, NSLMgrNotifyUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(thePluginAsyncInfo);
}

void InvokeNSLClientNotifyUPP(NSLClientAsyncInfo* theClientAsyncInfo, NSLClientNotifyUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(theClientAsyncInfo);
}

UInt32 NSLLibraryVersion(void)
{
	// Darling has no Network Services Location plugin service.
	return 0;
}

NSLError NSLStandardRegisterURL(NSLPath urlToRegister, NSLNeighborhood neighborhoodToRegisterIn)
{
	return nslError(urlToRegister ? kNSLNoPluginsFound : kNSLErrNullPtrError);
}

NSLError NSLStandardDeregisterURL(NSLPath urlToDeregister, NSLNeighborhood neighborhoodToDeregisterIn)
{
	return nslError(urlToDeregister ? kNSLNoPluginsFound : kNSLErrNullPtrError);
}

static Boolean unreserved(unsigned char byte)
{
	return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
		(byte >= '0' && byte <= '9') || (byte && strchr("-_.!~*'()", byte) != NULL);
}

OSStatus NSLHexEncodeText(const char* rawText, UInt16 rawTextLen, char* newTextBuffer,
	UInt16* newTextBufferLen, Boolean* textChanged)
{
	if (!rawText || !newTextBufferLen || !textChanged)
		return kNSLErrNullPtrError;
	size_t length = 0;
	for (size_t i = 0; i < rawTextLen; ++i)
		length += unreserved(rawText[i]) ? 1 : 3;
	*textChanged = length != rawTextLen;
	UInt16 capacity = *newTextBufferLen;
	// GUESS: Lengths count bytes only, including for a short-buffer size query.
	*newTextBufferLen = length > UINT16_MAX ? UINT16_MAX : (UInt16) length;
	if (length > capacity || (length && !newTextBuffer))
		return kNSLBufferTooSmallForData;
	static const char hex[] = "0123456789ABCDEF";
	// Expand backwards so an in-place conversion can reuse the same storage.
	for (size_t i = rawTextLen; i;) {
		unsigned char byte = rawText[--i];
		if (unreserved(byte))
			newTextBuffer[--length] = byte;
		else {
			newTextBuffer[--length] = hex[byte & 15];
			newTextBuffer[--length] = hex[byte >> 4];
			newTextBuffer[--length] = '%';
		}
	}
	return noErr;
}

static int hexValue(unsigned char byte)
{
	if (byte >= '0' && byte <= '9')
		return byte - '0';
	if (byte >= 'A' && byte <= 'F')
		return byte - 'A' + 10;
	if (byte >= 'a' && byte <= 'f')
		return byte - 'a' + 10;
	return -1;
}

OSStatus NSLHexDecodeText(const char* encodedText, UInt16 encodedTextLen, char* decodedTextBuffer,
	UInt16* decodedTextBufferLen, Boolean* textChanged)
{
	if (!encodedText || !decodedTextBufferLen || !textChanged)
		return kNSLErrNullPtrError;
	size_t length = 0;
	for (size_t i = 0; i < encodedTextLen; ++i) {
		if (encodedText[i] == '%') {
			if (encodedTextLen - i < 3 || hexValue(encodedText[i + 1]) < 0 || hexValue(encodedText[i + 2]) < 0)
				return kNSLBadURLSyntax;
			i += 2;
		}
		++length;
	}
	*textChanged = length != encodedTextLen;
	UInt16 capacity = *decodedTextBufferLen;
	*decodedTextBufferLen = length;
	if (length > capacity || (length && !decodedTextBuffer))
		return kNSLBufferTooSmallForData;
	for (size_t i = 0, pos = 0; i < encodedTextLen; ++i) {
		int byte = (unsigned char) encodedText[i];
		if (byte == '%') {
			byte = (hexValue(encodedText[i + 1]) << 4) | hexValue(encodedText[i + 2]);
			i += 2;
		}
		decodedTextBuffer[pos++] = byte;
	}
	return noErr;
}

static char* listText(NSLServicesList list)
{
	if (!list)
		return NULL;
	Size size = GetHandleSize(list);
	if (size < (Size) sizeof(NSLServicesListHeader) + 1 || !*list)
		return NULL;
	NSLServicesListHeader* header = (NSLServicesListHeader*) *list;
	if (header->logicalLen >= (size_t) size - sizeof(*header))
		return NULL;
	char* text = (char*) (header + 1);
	return text[header->logicalLen] == 0 ? text : NULL;
}

NSLServicesList NSLMakeNewServicesList(const char* initialServiceList)
{
	const char* text = initialServiceList ? initialServiceList : "";
	size_t length = strlen(text);
	if (length >= UINT16_MAX)
		return NULL;
	NSLServicesList list = NewHandle(sizeof(NSLServicesListHeader) + length + 1);
	if (!list)
		return NULL;
	NSLServicesListHeader* header = (NSLServicesListHeader*) *list;
	header->numServices = *text ? 1 : 0;
	for (const char* p = text; *p; ++p)
		header->numServices += *p == kNSLURLDelimiter;
	header->logicalLen = length;
	memcpy(header + 1, text, length + 1);
	return list;
}

Boolean NSLServiceIsInServiceList(NSLServicesList serviceList, NSLServiceType svcToFind)
{
	const char* text = listText(serviceList);
	if (!text || !svcToFind || !*svcToFind)
		return false;
	size_t size = strlen(svcToFind);
	while (*text) {
		const char* delimiter = strchr(text, kNSLURLDelimiter);
		size_t length = delimiter ? (size_t) (delimiter - text) : strlen(text);
		if (size == length && strncasecmp(text, svcToFind, size) == 0)
			return true;
		if (!delimiter)
			break;
		text = delimiter + 1;
	}
	return false;
}

NSLError NSLAddServiceToServicesList(NSLServicesList serviceList, NSLServiceType serviceType)
{
	const char* text = listText(serviceList);
	if (!text)
		return nslError(kNSLNullListPtr);
	if (!serviceType || !*serviceType || strchr(serviceType, kNSLURLDelimiter))
		return nslError(kNSLBadServiceTypeErr);
	if (NSLServiceIsInServiceList(serviceList, serviceType))
		return nslError(noErr);
	size_t length = strlen(text);
	size_t added = strlen(serviceType);
	if (added >= UINT16_MAX - length - (length != 0))
		return nslError(kNSLBufferTooSmallForData);
	char* copy = strdup(serviceType);
	if (!copy)
		return nslError(memFullErr);
	size_t total = length + (length != 0) + added;
	SetHandleSize(serviceList, sizeof(NSLServicesListHeader) + total + 1);
	OSStatus status = MemError();
	if (status == noErr) {
		NSLServicesListHeader* header = (NSLServicesListHeader*) *serviceList;
		char* next = (char*) (header + 1) + length;
		if (length)
			*next++ = kNSLURLDelimiter;
		memcpy(next, copy, added + 1);
		header->logicalLen = total;
		header->numServices++;
	}
	free(copy);
	return nslError(status);
}

void NSLDisposeServicesList(NSLServicesList theList)
{
	if (theList)
		DisposeHandle(theList);
}

NSLNeighborhood NSLMakeNewNeighborhood(const char* name, const char* protocolList)
{
	if (!name)
		return NULL;
	if (!protocolList)
		protocolList = "";
	size_t nameSize = strlen(name) + 1;
	size_t protocolSize = strlen(protocolList) + 1;
	if (nameSize > UINT16_MAX || protocolSize > UINT16_MAX - nameSize)
		return NULL;
	// GUESS: Keep the two strings together in the opaque neighborhood record.
	NSLNeighborhood neighborhood = malloc(nameSize + protocolSize);
	if (neighborhood) {
		memcpy(neighborhood, name, nameSize);
		memcpy(neighborhood + nameSize, protocolList, protocolSize);
	}
	return neighborhood;
}

long NSLGetNeighborhoodLength(NSLNeighborhood neighborhood)
{
	if (!neighborhood)
		return 0;
	size_t nameSize = strlen((const char*) neighborhood) + 1;
	return nameSize + strlen((const char*) neighborhood + nameSize) + 1;
}

NSLNeighborhood NSLCopyNeighborhood(NSLNeighborhood neighborhood)
{
	if (!neighborhood)
		return NULL;
	size_t length = NSLGetNeighborhoodLength(neighborhood);
	NSLNeighborhood copy = malloc(length);
	if (copy)
		memcpy(copy, neighborhood, length);
	return copy;
}

NSLNeighborhood NSLFreeNeighborhood(NSLNeighborhood neighborhood)
{
	free(neighborhood);
	return NULL;
}

void NSLGetNameFromNeighborhood(NSLNeighborhood neighborhood, char** name, long* length)
{
	if (name)
		*name = (char*) neighborhood;
	if (length)
		*length = neighborhood ? strlen((const char*) neighborhood) : 0;
}

OSStatus NSLMakeServicesRequestPB(NSLServicesList serviceList, NSLTypedDataPtr* newDataPtr)
{
	if (!newDataPtr)
		return kNSLErrNullPtrError;
	*newDataPtr = NULL;
	const char* text = listText(serviceList);
	if (!text)
		return kNSLNullListPtr;
	size_t length = strlen(text);
	NSLTypedDataPtr data = malloc(sizeof(*data) + length + 1);
	if (!data)
		return memFullErr;
	// GUESS: The service request payload is the delimited, terminated list following the typed header.
	data->dataType = kNSLDataType;
	data->lengthOfData = length + 1;
	memcpy(data + 1, text, length + 1);
	*newDataPtr = data;
	return noErr;
}

NSLTypedDataPtr NSLFreeTypedDataPtr(NSLTypedDataPtr nslTypeData)
{
	free(nslTypeData);
	return NULL;
}

OSStatus NSLParseServicesRequestPB(NSLTypedDataPtr data, char** serviceListPtr, UInt16* serviceListLen)
{
	if (serviceListPtr)
		*serviceListPtr = NULL;
	if (serviceListLen)
		*serviceListLen = 0;
	if (!data || !serviceListPtr || !serviceListLen)
		return kNSLErrNullPtrError;
	if (data->dataType != kNSLDataType || !data->lengthOfData || data->lengthOfData > UINT16_MAX)
		return kNSLBadDataTypeErr;
	char* list = (char*) (data + 1);
	if (memchr(list, 0, data->lengthOfData) != list + data->lengthOfData - 1)
		return kNSLBadDataTypeErr;
	*serviceListPtr = list;
	*serviceListLen = data->lengthOfData - 1;
	return noErr;
}

Boolean NSLGetNextUrl(NSLClientAsyncInfoPtr infoPtr, char** urlPtr, long* urlLength)
{
	// No discovery plugin supplies result buffers.
	if (urlPtr)
		*urlPtr = NULL;
	if (urlLength)
		*urlLength = 0;
	return false;
}

Boolean NSLGetNextNeighborhood(NSLClientAsyncInfoPtr infoPtr, NSLNeighborhood* neighborhood, long* neighborhoodLength)
{
	if (neighborhood)
		*neighborhood = NULL;
	if (neighborhoodLength)
		*neighborhoodLength = 0;
	return false;
}

OSStatus NSLErrorToString(NSLError error, char* errorString, char* solutionString)
{
	if (!errorString || !solutionString)
		return kNSLErrNullPtrError;
	const char* message;
	const char* solution = "";
	switch (error.theErr) {
		case noErr: message = ""; break;
		case kNSLBadURLSyntax: message = "Invalid URL."; break;
		case kNSLNoPluginsFound:
		case kNSLNoPluginsForSearch: message = "No network service discovery plugins are available."; break;
		case kNSLBufferTooSmallForData: message = "The result buffer is too small."; break;
		case kNSLBadReferenceErr: message = "Invalid network services reference."; break;
		default: return resNotFound;
	}
	strcpy(errorString, message);
	strcpy(solutionString, solution);
	return noErr;
}

OSStatus NSLOpenNavigationAPI(NSLClientRef* newRef)
{
	if (!newRef)
		return kNSLErrNullPtrError;
	*newRef = 0;
	return kNSLNoPluginsFound;
}

void NSLCloseNavigationAPI(NSLClientRef theClient) {}

NSLError NSLPrepareRequest(NSLClientNotifyUPP notifier, void* contextPtr, NSLClientRef theClient, NSLRequestRef* ref,
	char* bufPtr, unsigned long bufLen, NSLClientAsyncInfoPtr* infoPtr)
{
	if (!ref || !infoPtr || !bufPtr)
		return nslError(kNSLErrNullPtrError);
	*ref = 0;
	*infoPtr = NULL;
	return nslError(kNSLBadReferenceErr);
}

NSLError NSLStartNeighborhoodLookup(NSLRequestRef ref, NSLNeighborhood neighborhood, NSLClientAsyncInfo* asyncInfo)
{
	return nslError(asyncInfo ? kNSLBadReferenceErr : kNSLBadClientInfoPtr);
}

NSLError NSLStartServicesLookup(NSLRequestRef ref, NSLNeighborhood neighborhood, NSLTypedDataPtr requestData,
	NSLClientAsyncInfo* asyncInfo)
{
	return nslError(asyncInfo ? kNSLBadReferenceErr : kNSLBadClientInfoPtr);
}

NSLError NSLContinueLookup(NSLClientAsyncInfo* asyncInfo)
{
	return nslError(asyncInfo ? kNSLCannotContinueLookup : kNSLBadClientInfoPtr);
}

NSLError NSLCancelRequest(NSLRequestRef ref) { return nslError(kNSLBadReferenceErr); }
NSLError NSLDeleteRequest(NSLRequestRef ref) { return nslError(kNSLBadReferenceErr); }

OSStatus NSLParseServiceRegistrationPB(NSLTypedDataPtr newDataPtr, NSLNeighborhood* neighborhoodPtr,
	UInt16* neighborhoodLen, char** urlPtr, UInt16* urlLen)
{
	if (neighborhoodPtr)
		*neighborhoodPtr = NULL;
	if (neighborhoodLen)
		*neighborhoodLen = 0;
	if (urlPtr)
		*urlPtr = NULL;
	if (urlLen)
		*urlLen = 0;
	if (!newDataPtr || !neighborhoodPtr || !neighborhoodLen || !urlPtr || !urlLen)
		return kNSLErrNullPtrError;
	size_t size = newDataPtr->lengthOfData;
	if (newDataPtr->dataType != kNSLDataType || size < 4 || size > UINT16_MAX)
		return kNSLBadDataTypeErr;

	// GUESS: Registration data contains the opaque neighborhood followed by its URL.
	char* first = (char*) (newDataPtr + 1);
	char* end = first + size;
	char* nameEnd = memchr(first, 0, size - 2);
	if (!nameEnd)
		return kNSLBadDataTypeErr;
	char* protocolEnd = memchr(nameEnd + 1, 0, end - nameEnd - 2);
	if (!protocolEnd)
		return kNSLBadDataTypeErr;
	char* url = protocolEnd + 1;
	if (memchr(url, 0, end - url) != end - 1)
		return kNSLBadDataTypeErr;
	char* scheme;
	UInt16 schemeLength;
	OSStatus status = NSLGetServiceFromURL(url, &scheme, &schemeLength);
	if (status != noErr)
		return status;
	*neighborhoodPtr = (NSLNeighborhood) first;
	*neighborhoodLen = url - first;
	*urlPtr = url;
	*urlLen = end - url - 1;
	return noErr;
}

static const UInt8* nextResourceString(const UInt8** cursor, const UInt8* end)
{
	const UInt8* string = *cursor;
	if (string >= end || (size_t) (end - string - 1) < string[0])
		return NULL;
	*cursor += string[0] + 1;
	return string;
}

static void copyResourceString(char* out, const UInt8* string)
{
	memcpy(out, string + 1, string[0]);
	out[string[0]] = 0;
}

static OSStatus copyErrorStrings(OSStatus status, const UInt8* bytes, Size size,
	char* errorString, char* solutionString)
{
	if (size < 2)
		return resNotFound;
	UInt16 count = ((UInt16) bytes[0] << 8) | bytes[1];
	const UInt8* end = bytes + size;
	const UInt8* cursor = bytes + 2;
	// GUESS: Treat STR# as a single pair or a table of decimal error, message and solution triples.
	if (count == 2) {
		const UInt8* message = nextResourceString(&cursor, end);
		const UInt8* solution = nextResourceString(&cursor, end);
		if (message && solution) {
			copyResourceString(errorString, message);
			copyResourceString(solutionString, solution);
			return noErr;
		}
	}
	for (UInt16 i = 0; count % 3 == 0 && i < count; i += 3) {
		const UInt8* number = nextResourceString(&cursor, end);
		const UInt8* message = nextResourceString(&cursor, end);
		const UInt8* solution = nextResourceString(&cursor, end);
		if (!number || !message || !solution)
			break;
		char text[256];
		copyResourceString(text, number);
		char* tail;
		long code = strtol(text, &tail, 10);
		if (tail != text && !*tail && code == status) {
			copyResourceString(errorString, message);
			copyResourceString(solutionString, solution);
			return noErr;
		}
	}
	return resNotFound;
}

OSStatus NSLGetErrorStringsFromResource(OSStatus theErr, const FSSpec* fileSpecPtr, SInt16 errorResID,
	char* errorString, char* solutionString)
{
	if (errorString)
		*errorString = 0;
	if (solutionString)
		*solutionString = 0;
	if (!fileSpecPtr || !errorString || !solutionString)
		return kNSLErrNullPtrError;
	ResFileRefNum saved = CurResFile();
	// An access path of our own: FSpOpenResFile() would give back the program's open one, which is closed below.
	FSRef fileRef;
	OSStatus openStatus = FSpMakeFSRef(fileSpecPtr, &fileRef);
	if (openStatus != noErr)
		return openStatus;
	ResFileRefNum file = FSOpenResFile(&fileRef, fsRdPerm);
	if (file == -1)
		return ResError();
	UseResFile(file);
	Handle strings = Get1Resource('STR#', errorResID);
	OSStatus status = resNotFound;
	if (strings) {
		Size size = GetHandleSize(strings);
		SInt8 state = HGetState(strings);
		HLock(strings);
		if (*strings)
			status = copyErrorStrings(theErr, (const UInt8*) *strings, size, errorString, solutionString);
		HSetState(strings, state);
		ReleaseResource(strings);
	}
	CloseResFile(file);
	UseResFile(saved);
	return status;
}

OSStatus NSLGetServiceFromURL(char* theURL, char** svcString, UInt16* svcLen)
{
	if (svcString)
		*svcString = NULL;
	if (svcLen)
		*svcLen = 0;
	if (!theURL || !svcString || !svcLen)
		return kNSLErrNullPtrError;
	size_t length = strcspn(theURL, ":");
	if (!length || length > UINT16_MAX || theURL[length] != ':')
		return kNSLBadURLSyntax;
	for (size_t i = 0; i < length; ++i) {
		unsigned char c = theURL[i];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
			continue;
		if (!i || !((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))
			return kNSLBadURLSyntax;
	}
	*svcString = theURL;
	*svcLen = length;
	return noErr;
}

OSErr NSLNewThread(ThreadStyle threadStyle, ThreadEntryProcPtr threadEntry, void* threadParam, Size stackSize,
	ThreadOptions options, void** threadResult, ThreadID* threadMade)
{
	return NewThread(threadStyle, threadEntry, threadParam, stackSize, options, threadResult, threadMade);
}

OSErr NSLDisposeThread(ThreadID threadToDump, void* threadResult, Boolean recycleThread)
{
	return DisposeThread(threadToDump, threadResult, recycleThread);
}

#endif
