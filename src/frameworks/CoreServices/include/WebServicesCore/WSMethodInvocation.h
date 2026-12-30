/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _WEBSERVICESCORE_WSMETHODINVOCATION_H_
#define _WEBSERVICESCORE_WSMETHODINVOCATION_H_

#include <WebServicesCore/WSTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SOAP call style and body encoding parameters */
extern const CFStringRef kWSSOAPStyleDoc;
extern const CFStringRef kWSSOAPStyleRPC;
extern const CFStringRef kWSSOAPBodyEncodingStyle;
extern const CFStringRef kWSSOAPMethodNamespaceURI;

/* Protocol names */
extern const CFStringRef kWSSOAP1999Protocol;
extern const CFStringRef kWSSOAP2001Protocol;
extern const CFStringRef kWSXMLRPCProtocol;

/* Keys of a method invocation result dictionary */
extern const CFStringRef kWSMethodInvocationResult;
extern const CFStringRef kWSFaultString;
extern const CFStringRef kWSFaultCode;
extern const CFStringRef kWSFaultExtra;
extern const CFStringRef kWSHTTPMessage;

typedef struct OpaqueWSMethodInvocationRef* WSMethodInvocationRef;
typedef void (*WSMethodInvocationCallBackProcPtr)(WSMethodInvocationRef invocation, void* info, CFDictionaryRef outRef);
typedef CFStringRef (*WSMethodInvocationSerializationProcPtr)(WSMethodInvocationRef invocation, CFTypeRef obj, void* info);
typedef CFTypeRef (*WSMethodInvocationDeserializationProcPtr)(WSMethodInvocationRef invocation, CFXMLTreeRef msgRoot,
	CFXMLTreeRef deserializeRoot, void* info);

CFTypeID WSMethodInvocationGetTypeID(void);
WSMethodInvocationRef WSMethodInvocationCreate(CFURLRef url, CFStringRef methodName, CFStringRef
	protocol);
WSMethodInvocationRef WSMethodInvocationCreateFromSerialization(CFDataRef contract);
CFDataRef WSMethodInvocationCopySerialization(WSMethodInvocationRef invocation);
void WSMethodInvocationSetParameters(WSMethodInvocationRef invocation, CFDictionaryRef parameters,
	CFArrayRef parameterOrder);
CFDictionaryRef WSMethodInvocationCopyParameters(WSMethodInvocationRef invocation, CFArrayRef
	*parameterOrder);
void WSMethodInvocationSetProperty(WSMethodInvocationRef invocation, CFStringRef propertyName, CFTypeRef
	propertyValue);
CFTypeRef WSMethodInvocationCopyProperty(WSMethodInvocationRef invocation, CFStringRef propertyName);
CFDictionaryRef WSMethodInvocationInvoke(WSMethodInvocationRef invocation);
void WSMethodInvocationSetCallBack(WSMethodInvocationRef invocation, WSMethodInvocationCallBackProcPtr
	clientCB, WSClientContext *context);
void WSMethodInvocationScheduleWithRunLoop(WSMethodInvocationRef invocation, CFRunLoopRef runLoop,
	CFStringRef runLoopMode);
void WSMethodInvocationUnscheduleFromRunLoop(WSMethodInvocationRef invocation, CFRunLoopRef runLoop,
	CFStringRef runLoopMode);
Boolean WSMethodResultIsFault(CFDictionaryRef methodResult);
void WSMethodInvocationAddSerializationOverride(WSMethodInvocationRef invocation, CFTypeID objType,
	WSMethodInvocationSerializationProcPtr serializationProc, WSClientContext *context);
void WSMethodInvocationAddDeserializationOverride(WSMethodInvocationRef invocation, CFStringRef
	typeNamespace, CFStringRef typeName, WSMethodInvocationDeserializationProcPtr deserializationProc,
	WSClientContext *context);

#ifdef __cplusplus
}
#endif

#endif
