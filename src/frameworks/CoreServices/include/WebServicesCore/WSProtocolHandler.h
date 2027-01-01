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

#ifndef _WEBSERVICESCORE_WSPROTOCOLHANDLER_H_
#define _WEBSERVICESCORE_WSPROTOCOLHANDLER_H_

#include <WebServicesCore/WSTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueWSProtocolHandlerRef* WSProtocolHandlerRef;
typedef CFStringRef (*WSProtocolHandlerSerializationProcPtr)(WSProtocolHandlerRef protocol, CFTypeRef obj, void* info);
typedef CFTypeRef (*WSProtocolHandlerDeserializationProcPtr)(WSProtocolHandlerRef protocol, CFXMLTreeRef msgRoot,
	CFXMLTreeRef deserializeRoot, void* info);

#define kWSMethodName CFSTR("/WSMethodName")
#define kWSMethodParameters CFSTR("/WSMethodParameters")
#define kWSMethodParameterOrder CFSTR("/WSMethodParameterOrder")

CFTypeID WSProtocolHandlerGetTypeID(void);
WSProtocolHandlerRef WSProtocolHandlerCreate(CFAllocatorRef allocator, CFStringRef protocol);
CFDictionaryRef WSProtocolHandlerCopyRequestDictionary(WSProtocolHandlerRef ref, CFDataRef data);
CFDictionaryRef WSProtocolHandlerCopyReplyDictionary(WSProtocolHandlerRef ref, CFStringRef methodName,
	CFDataRef data);
CFDataRef WSProtocolHandlerCopyReplyDocument(WSProtocolHandlerRef ref, CFDictionaryRef methodContext,
	CFTypeRef resultValue);
CFDataRef WSProtocolHandlerCopyFaultDocument(WSProtocolHandlerRef ref, CFDictionaryRef methodContext,
	CFDictionaryRef faultDict);
CFDataRef WSProtocolHandlerCopyRequestDocument(WSProtocolHandlerRef ref, CFStringRef methodName,
	CFDictionaryRef methodParams, CFArrayRef methodParamOrder, CFDictionaryRef methodExtras);
CFTypeRef WSProtocolHandlerCopyProperty(WSProtocolHandlerRef ref, CFStringRef propertyName);
void WSProtocolHandlerSetProperty(WSProtocolHandlerRef ref, CFStringRef propertyName, CFTypeRef
	propertyValue);
void WSProtocolHandlerSetSerializationOverride(WSProtocolHandlerRef protocol, CFTypeID objType,
	WSProtocolHandlerSerializationProcPtr serializationProc, WSClientContext *context);
void WSProtocolHandlerSetDeserializationOverride(WSProtocolHandlerRef protocol, CFStringRef
	typeNamespace, CFStringRef typeName, WSProtocolHandlerDeserializationProcPtr deserializationProc,
	WSClientContext *context);

#ifdef __cplusplus
}
#endif

#endif
