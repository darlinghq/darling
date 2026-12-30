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

#ifndef _OSSERVICES_NSLCORE_H
#define _OSSERVICES_NSLCORE_H

#include <CarbonCore/CarbonCore.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

enum {
	kNSLDefaultListSize = 256,
	kNSLURLDelimiter = ',',
	kNSLNoContext = 0,
	kNSLSearchStateBufferFull = 1,
	kNSLSearchStateOnGoing = 2,
	kNSLSearchStateComplete = 3,
	kNSLSearchStateStalled = 4,
	kNSLWaitingForContinue = 5,
	kNSLServicesLookupDataEvent = 6,
	kNSLNeighborhoodLookupDataEvent = 7,
	kNSLNewDataEvent = 8,
	kNSLContinueLookupEvent = 9,
};
#define kNSLDataType 'NSL_'
#define kNSLErrorNoErr { noErr, kNSLNoContext }

typedef UInt16 NSLSearchState;
typedef UInt32 NSLEventCode;
typedef UInt32 NSLClientRef;
typedef UInt32 NSLRequestRef;
typedef char* NSLPath;
typedef char* NSLServiceType;
typedef Handle NSLServicesList;
typedef unsigned char* NSLNeighborhood;

#pragma options align=mac68k
typedef struct NSLError {
	OSStatus theErr;
	UInt32 theContext;
} NSLError;

typedef struct NSLClientAsyncInfo {
	void* clientContextPtr;
	void* mgrContextPtr;
	char* resultBuffer;
	long bufferLen;
	long maxBufferSize;
	UInt32 startTime;
	UInt32 intStartTime;
	UInt32 maxSearchTime;
	UInt32 alertInterval;
	UInt32 totalItems;
	UInt32 alertThreshold;
	NSLSearchState searchState;
	NSLError searchResult;
	NSLEventCode searchDataType;
} NSLClientAsyncInfo;

typedef struct NSLPluginAsyncInfo {
	void* mgrContextPtr;
	void* pluginContextPtr;
	void* pluginPtr;
	char* resultBuffer;
	long bufferLen;
	long maxBufferSize;
	UInt32 maxSearchTime;
	UInt32 reserved1;
	UInt32 reserved2;
	UInt32 reserved3;
	NSLClientRef clientRef;
	NSLRequestRef requestRef;
	NSLSearchState searchState;
	OSStatus searchResult;
} NSLPluginAsyncInfo;

typedef struct NSLTypedData {
	unsigned long dataType;
	unsigned long lengthOfData;
} NSLTypedData;

typedef struct NSLServicesListHeader {
	unsigned long numServices;
	unsigned long logicalLen;
} NSLServicesListHeader;
#pragma options align=reset

typedef NSLError* NSLErrorPtr;
typedef NSLClientAsyncInfo* NSLClientAsyncInfoPtr;
typedef NSLPluginAsyncInfo* NSLPluginAsyncInfoPtr;
typedef NSLTypedData* NSLTypedDataPtr;
typedef NSLServicesListHeader* NSLServicesListHeaderPtr;
typedef void (*NSLMgrNotifyProcPtr)(NSLPluginAsyncInfo* thePluginAsyncInfo);
typedef void (*NSLClientNotifyProcPtr)(NSLClientAsyncInfo* theClientAsyncInfo);
typedef NSLMgrNotifyProcPtr NSLMgrNotifyUPP;
typedef NSLClientNotifyProcPtr NSLClientNotifyUPP;

NSLMgrNotifyUPP NewNSLMgrNotifyUPP(NSLMgrNotifyProcPtr userRoutine);
NSLClientNotifyUPP NewNSLClientNotifyUPP(NSLClientNotifyProcPtr userRoutine);
void DisposeNSLMgrNotifyUPP(NSLMgrNotifyUPP userUPP);
void DisposeNSLClientNotifyUPP(NSLClientNotifyUPP userUPP);
void InvokeNSLMgrNotifyUPP(NSLPluginAsyncInfo *thePluginAsyncInfo, NSLMgrNotifyUPP userUPP);
void InvokeNSLClientNotifyUPP(NSLClientAsyncInfo *theClientAsyncInfo, NSLClientNotifyUPP userUPP);
UInt32 NSLLibraryVersion(void);
NSLError NSLStandardRegisterURL(NSLPath urlToRegister, NSLNeighborhood neighborhoodToRegisterIn);
NSLError NSLStandardDeregisterURL(NSLPath urlToDeregister, NSLNeighborhood
	neighborhoodToDeregisterIn);
OSStatus NSLHexEncodeText(const char *rawText, UInt16 rawTextLen, char *newTextBuffer, UInt16
	*newTextBufferLen, Boolean *textChanged);
OSStatus NSLHexDecodeText(const char *encodedText, UInt16 encodedTextLen, char *decodedTextBuffer,
	UInt16 *decodedTextBufferLen, Boolean *textChanged);
NSLServicesList NSLMakeNewServicesList(const char *initialServiceList);
NSLError NSLAddServiceToServicesList(NSLServicesList serviceList, NSLServiceType serviceType);
void NSLDisposeServicesList(NSLServicesList theList);
NSLNeighborhood NSLMakeNewNeighborhood(const char *name, const char *protocolList);
NSLNeighborhood NSLCopyNeighborhood(NSLNeighborhood neighborhood);
NSLNeighborhood NSLFreeNeighborhood(NSLNeighborhood neighborhood);
void NSLGetNameFromNeighborhood(NSLNeighborhood neighborhood, char ** name, long *length);
OSStatus NSLMakeServicesRequestPB(NSLServicesList serviceList, NSLTypedDataPtr *newDataPtr);
NSLTypedDataPtr NSLFreeTypedDataPtr(NSLTypedDataPtr nslTypeData);
Boolean NSLGetNextUrl(NSLClientAsyncInfoPtr infoPtr, char ** urlPtr, long *urlLength);
Boolean NSLGetNextNeighborhood(NSLClientAsyncInfoPtr infoPtr, NSLNeighborhood *neighborhood, long
	*neighborhoodLength);
OSStatus NSLErrorToString(NSLError theErr, char *errorString, char *solutionString);
OSStatus NSLOpenNavigationAPI(NSLClientRef *newRef);
void NSLCloseNavigationAPI(NSLClientRef theClient);
NSLError NSLPrepareRequest(NSLClientNotifyUPP notifier, void *contextPtr, NSLClientRef theClient,
	NSLRequestRef *ref, char *bufPtr, unsigned long bufLen, NSLClientAsyncInfoPtr *infoPtr);
NSLError NSLStartNeighborhoodLookup(NSLRequestRef ref, NSLNeighborhood neighborhood,
	NSLClientAsyncInfo *asyncInfo);
NSLError NSLStartServicesLookup(NSLRequestRef ref, NSLNeighborhood neighborhood, NSLTypedDataPtr
	requestData, NSLClientAsyncInfo *asyncInfo);
NSLError NSLContinueLookup(NSLClientAsyncInfo *asyncInfo);
NSLError NSLCancelRequest(NSLRequestRef ref);
NSLError NSLDeleteRequest(NSLRequestRef ref);
OSStatus NSLParseServicesRequestPB(NSLTypedDataPtr newDataPtr, char ** serviceListPtr, UInt16
	*serviceListLen);
OSStatus NSLParseServiceRegistrationPB(NSLTypedDataPtr newDataPtr, NSLNeighborhood *neighborhoodPtr,
	UInt16 *neighborhoodLen, char ** urlPtr, UInt16 *urlLen);
OSStatus NSLGetErrorStringsFromResource(OSStatus theErr, const FSSpec *fileSpecPtr, SInt16
	errorResID, char *errorString, char *solutionString);
Boolean NSLServiceIsInServiceList(NSLServicesList serviceList, NSLServiceType svcToFind);
OSStatus NSLGetServiceFromURL(char *theURL, char ** svcString, UInt16 *svcLen);
long NSLGetNeighborhoodLength(NSLNeighborhood neighborhood);
OSErr NSLNewThread(ThreadStyle threadStyle, ThreadEntryProcPtr threadEntry, void *threadParam, Size
	stackSize, ThreadOptions options, void ** threadResult, ThreadID *threadMade);
OSErr NSLDisposeThread(ThreadID threadToDump, void *threadResult, Boolean recycleThread);

#ifdef __cplusplus
}
#endif
#endif

#endif
