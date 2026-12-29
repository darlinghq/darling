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

#include "WSInternal.h"

#include <CFNetwork/CFHTTPStream.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>
#include <stdlib.h>

typedef void (*WSFunction)(void);

typedef struct WSHook {
	struct WSHook* next;
	unsigned owners;
	CFStringRef key;
	WSFunction function;
	void* input;
	WSClientContext context;
} WSHook;

typedef struct WSJob WSJob;

struct OpaqueWSProtocolHandlerRef {
	CFRuntimeBase base;
	CFMutableDictionaryRef properties;
	WSHook* hooks;
};

struct OpaqueWSMethodInvocationRef {
	CFRuntimeBase base;
	CFURLRef url;
	CFStringRef name;
	WSProtocolHandlerRef protocol;
	CFDictionaryRef parameters;
	CFArrayRef order;
	WSHook* callback;
	WSJob* jobs;
};

struct WSJob {
	WSJob* next;
	unsigned owners;
	WSMethodInvocationRef invocation;
	CFRunLoopRef runLoop;
	CFStringRef mode;
	CFRunLoopSourceRef source;
	CFDictionaryRef result;
};

static pthread_mutex_t stateLock = PTHREAD_MUTEX_INITIALIZER;

static void releaseHook(WSHook* hook)
{
	if (!hook || __sync_sub_and_fetch(&hook->owners, 1))
		return;
	if (hook->context.release)
		hook->context.release(hook->context.info);
	if (hook->key)
		CFRelease(hook->key);
	free(hook);
}

static WSHook* retainHook(WSHook* hook)
{
	if (hook)
		__sync_add_and_fetch(&hook->owners, 1);
	return hook;
}

static WSHook* makeHook(CFStringRef key, WSFunction function, void* input, const WSClientContext* context)
{
	if (!function || (context && context->version != 0))
		return NULL;
	WSHook* hook = calloc(1, sizeof(*hook));
	if (!hook)
		return NULL;
	hook->owners = 1;
	hook->key = key ? CFStringCreateCopy(NULL, key) : NULL;
	hook->function = function;
	hook->input = input;
	if (context) {
		hook->context = *context;
		if (hook->context.retain)
			hook->context.info = hook->context.retain(hook->context.info);
	}
	return hook;
}

static void finalizeProtocol(CFTypeRef object)
{
	WSProtocolHandlerRef ref = (WSProtocolHandlerRef) object;
	if (ref->properties)
		CFRelease(ref->properties);
	for (WSHook* hook = ref->hooks; hook;) {
		WSHook* next = hook->next;
		releaseHook(hook);
		hook = next;
	}
}

static void finalizeInvocation(CFTypeRef object)
{
	WSMethodInvocationRef ref = (WSMethodInvocationRef) object;
	if (ref->url) CFRelease(ref->url);
	if (ref->name) CFRelease(ref->name);
	if (ref->protocol) CFRelease(ref->protocol);
	if (ref->parameters) CFRelease(ref->parameters);
	if (ref->order) CFRelease(ref->order);
	releaseHook(ref->callback);
}

static CFTypeID protocolType, invocationType;
static void registerTypes(void)
{
	static const CFRuntimeClass protocolClass = { .className = "WSProtocolHandler", .finalize = finalizeProtocol };
	static const CFRuntimeClass invocationClass = { .className = "WSMethodInvocation", .finalize = finalizeInvocation };
	protocolType = _CFRuntimeRegisterClass(&protocolClass);
	invocationType = _CFRuntimeRegisterClass(&invocationClass);
}

static void ensureTypes(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerTypes);
}

CFTypeID WSProtocolHandlerGetTypeID(void)
{
	ensureTypes();
	return protocolType;
}

CFTypeID WSMethodInvocationGetTypeID(void)
{
	ensureTypes();
	return invocationType;
}

static Boolean hasType(CFTypeRef ref, CFTypeID type)
{
	return ref && CFGetTypeID(ref) == type;
}

WSProtocolHandlerRef WSProtocolHandlerCreate(CFAllocatorRef allocator, CFStringRef protocol)
{
	// XML-RPC is supported. The SOAP codecs are unavailable.
	if (!hasType(protocol, CFStringGetTypeID()) || !CFEqual(protocol, kWSXMLRPCProtocol))
		return NULL;
	WSProtocolHandlerRef ref = (WSProtocolHandlerRef) _CFRuntimeCreateInstance(allocator, WSProtocolHandlerGetTypeID(),
		sizeof(*ref) - sizeof(CFRuntimeBase), NULL);
	if (!ref)
		return NULL;
	ref->properties = CFDictionaryCreateMutable(allocator, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!ref->properties) {
		CFRelease(ref);
		return NULL;
	}
	return ref;
}

static CFStringRef typeKey(CFTypeID type)
{
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("CF:%lu"), (unsigned long) type);
}

static CFStringRef xmlKey(CFStringRef space, CFStringRef name)
{
	if (!hasType(name, CFStringGetTypeID()) || (space && !hasType(space, CFStringGetTypeID())))
		return NULL;
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("XML:%@|%@"), space ? space : CFSTR(""), name);
}

static void setHook(WSProtocolHandlerRef ref, CFStringRef key, WSFunction function, void* input, WSClientContext* context)
{
	if (!key)
		return;
	if (!hasType(ref, WSProtocolHandlerGetTypeID())) {
		CFRelease(key);
		return;
	}
	WSHook* next = makeHook(key, function, input, context);
	pthread_mutex_lock(&stateLock);
	WSHook** link = &ref->hooks;
	while (*link && !CFEqual((*link)->key, key))
		link = &(*link)->next;
	WSHook* existing = *link;
	if (next) {
		next->next = existing ? existing->next : NULL;
		*link = next;
	} else if (existing && !function) {
		*link = existing->next;
	} else {
		existing = NULL;
	}
	pthread_mutex_unlock(&stateLock);
	releaseHook(existing);
	CFRelease(key);
}

static WSHook* copyHook(WSProtocolHandlerRef ref, CFStringRef key)
{
	if (!key)
		return NULL;
	pthread_mutex_lock(&stateLock);
	WSHook* hook = ref->hooks;
	while (hook && !CFEqual(hook->key, key))
		hook = hook->next;
	retainHook(hook);
	pthread_mutex_unlock(&stateLock);
	CFRelease(key);
	return hook;
}

static CFStringRef writeOverride(CFTypeRef object, void* info)
{
	WSProtocolHandlerRef ref = info;
	WSHook* hook = copyHook(ref, typeKey(CFGetTypeID(object)));
	if (!hook)
		return NULL;
	// Invocation hooks take the invocation, while protocol hooks take the handler.
	CFStringRef result = hook->input ?
		((WSMethodInvocationSerializationProcPtr) hook->function)(hook->input, object, hook->context.info) :
		((WSProtocolHandlerSerializationProcPtr) hook->function)(ref, object, hook->context.info);
	releaseHook(hook);
	return result;
}

static CFTypeRef readOverride(CFXMLTreeRef root, CFXMLTreeRef tree, void* info)
{
	WSProtocolHandlerRef ref = info;
	CFXMLNodeRef node = CFXMLTreeGetNode(tree);
	WSHook* hook = copyHook(ref, xmlKey(NULL, CFXMLNodeGetString(node)));
	if (!hook)
		return NULL;
	CFTypeRef result = hook->input ?
		((WSMethodInvocationDeserializationProcPtr) hook->function)(hook->input, root, tree, hook->context.info) :
		((WSProtocolHandlerDeserializationProcPtr) hook->function)(ref, root, tree, hook->context.info);
	releaseHook(hook);
	return result;
}

static WSCodec getCodec(WSProtocolHandlerRef ref)
{
	return (WSCodec) { writeOverride, readOverride, ref };
}

CFDictionaryRef WSProtocolHandlerCopyRequestDictionary(WSProtocolHandlerRef ref, CFDataRef data)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()))
		return NULL;
	WSCodec codec = getCodec(ref);
	return WSXMLRPCParse(data, false, &codec);
}

CFDictionaryRef WSProtocolHandlerCopyReplyDictionary(WSProtocolHandlerRef ref, CFStringRef methodName, CFDataRef data)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()))
		return NULL;
	WSCodec codec = getCodec(ref);
	return WSXMLRPCParse(data, true, &codec);
}

CFDataRef WSProtocolHandlerCopyRequestDocument(WSProtocolHandlerRef ref, CFStringRef methodName, CFDictionaryRef methodParams,
	CFArrayRef methodParamOrder, CFDictionaryRef methodExtras)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()))
		return NULL;
	WSCodec codec = getCodec(ref);
	return WSXMLRPCRequest(methodName, methodParams, methodParamOrder, &codec);
}

CFDataRef WSProtocolHandlerCopyReplyDocument(WSProtocolHandlerRef ref, CFDictionaryRef methodContext, CFTypeRef resultValue)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()))
		return NULL;
	WSCodec codec = getCodec(ref);
	return WSXMLRPCReply(resultValue, false, &codec);
}

CFDataRef WSProtocolHandlerCopyFaultDocument(WSProtocolHandlerRef ref, CFDictionaryRef methodContext, CFDictionaryRef faultDict)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()) || !hasType(faultDict, CFDictionaryGetTypeID()))
		return NULL;
	const void* keys[] = { CFSTR("faultCode"), CFSTR("faultString") };
	const void* values[] = { CFDictionaryGetValue(faultDict, kWSFaultCode), CFDictionaryGetValue(faultDict, kWSFaultString) };
	if (!hasType(values[0], CFNumberGetTypeID()) || !hasType(values[1], CFStringGetTypeID()))
		return NULL;
	CFDictionaryRef fault = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	if (!fault)
		return NULL;
	WSCodec codec = getCodec(ref);
	CFDataRef data = WSXMLRPCReply(fault, true, &codec);
	CFRelease(fault);
	return data;
}

CFTypeRef WSProtocolHandlerCopyProperty(WSProtocolHandlerRef ref, CFStringRef propertyName)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()) || !hasType(propertyName, CFStringGetTypeID()))
		return NULL;
	pthread_mutex_lock(&stateLock);
	CFTypeRef value = CFDictionaryGetValue(ref->properties, propertyName);
	if (value)
		CFRetain(value);
	pthread_mutex_unlock(&stateLock);
	return value;
}

void WSProtocolHandlerSetProperty(WSProtocolHandlerRef ref, CFStringRef propertyName, CFTypeRef propertyValue)
{
	if (!hasType(ref, WSProtocolHandlerGetTypeID()) || !hasType(propertyName, CFStringGetTypeID()))
		return;
	pthread_mutex_lock(&stateLock);
	CFTypeRef old = CFDictionaryGetValue(ref->properties, propertyName);
	if (old)
		CFRetain(old);
	if (propertyValue)
		CFDictionarySetValue(ref->properties, propertyName, propertyValue);
	else
		CFDictionaryRemoveValue(ref->properties, propertyName);
	pthread_mutex_unlock(&stateLock);
	if (old)
		CFRelease(old);
}

void WSProtocolHandlerSetSerializationOverride(WSProtocolHandlerRef protocol, CFTypeID objType,
	WSProtocolHandlerSerializationProcPtr serializationProc, WSClientContext* context)
{
	setHook(protocol, typeKey(objType), (WSFunction) serializationProc, NULL, context);
}

void WSProtocolHandlerSetDeserializationOverride(WSProtocolHandlerRef protocol, CFStringRef typeNamespace, CFStringRef typeName,
	WSProtocolHandlerDeserializationProcPtr deserializationProc, WSClientContext* context)
{
	setHook(protocol, xmlKey(typeNamespace, typeName), (WSFunction) deserializationProc, NULL, context);
}

WSMethodInvocationRef WSMethodInvocationCreate(CFURLRef url, CFStringRef methodName, CFStringRef protocol)
{
	if (!hasType(url, CFURLGetTypeID()) || !hasType(methodName, CFStringGetTypeID()))
		return NULL;
	WSProtocolHandlerRef handler = WSProtocolHandlerCreate(NULL, protocol);
	if (!handler)
		return NULL;
	WSMethodInvocationRef ref = (WSMethodInvocationRef) _CFRuntimeCreateInstance(NULL, WSMethodInvocationGetTypeID(),
		sizeof(*ref) - sizeof(CFRuntimeBase), NULL);
	if (!ref) {
		CFRelease(handler);
		return NULL;
	}
	ref->url = (CFURLRef) CFRetain(url);
	ref->name = CFStringCreateCopy(NULL, methodName);
	ref->protocol = handler;
	if (!ref->name) {
		CFRelease(ref);
		return NULL;
	}
	return ref;
}

void WSMethodInvocationSetParameters(WSMethodInvocationRef invocation, CFDictionaryRef parameters, CFArrayRef parameterOrder)
{
	if (!hasType(invocation, WSMethodInvocationGetTypeID()) ||
		(parameters && !hasType(parameters, CFDictionaryGetTypeID())) ||
		(parameterOrder && !hasType(parameterOrder, CFArrayGetTypeID())))
		return;
	CFDictionaryRef params = parameters ? CFDictionaryCreateCopy(NULL, parameters) : NULL;
	CFArrayRef order = parameterOrder ? CFArrayCreateCopy(NULL, parameterOrder) : NULL;
	if ((parameters && !params) || (parameterOrder && !order)) {
		if (params) CFRelease(params);
		if (order) CFRelease(order);
		return;
	}
	pthread_mutex_lock(&stateLock);
	CFDictionaryRef oldParams = invocation->parameters;
	CFArrayRef oldOrder = invocation->order;
	invocation->parameters = params;
	invocation->order = order;
	pthread_mutex_unlock(&stateLock);
	if (oldParams) CFRelease(oldParams);
	if (oldOrder) CFRelease(oldOrder);
}

CFDictionaryRef WSMethodInvocationCopyParameters(WSMethodInvocationRef invocation, CFArrayRef* parameterOrder)
{
	if (parameterOrder)
		*parameterOrder = NULL;
	if (!hasType(invocation, WSMethodInvocationGetTypeID()))
		return NULL;
	pthread_mutex_lock(&stateLock);
	CFDictionaryRef result = invocation->parameters;
	if (result)
		CFRetain(result);
	if (parameterOrder && invocation->order)
		*parameterOrder = (CFArrayRef) CFRetain(invocation->order);
	pthread_mutex_unlock(&stateLock);
	return result;
}

void WSMethodInvocationSetProperty(WSMethodInvocationRef invocation, CFStringRef propertyName, CFTypeRef propertyValue)
{
	if (hasType(invocation, WSMethodInvocationGetTypeID()))
		WSProtocolHandlerSetProperty(invocation->protocol, propertyName, propertyValue);
}

CFTypeRef WSMethodInvocationCopyProperty(WSMethodInvocationRef invocation, CFStringRef propertyName)
{
	return hasType(invocation, WSMethodInvocationGetTypeID()) ? WSProtocolHandlerCopyProperty(invocation->protocol, propertyName)
		: NULL;
}

CFDataRef WSMethodInvocationCopySerialization(WSMethodInvocationRef invocation)
{
	if (!hasType(invocation, WSMethodInvocationGetTypeID()))
		return NULL;
	CFMutableDictionaryRef archive = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	if (!archive)
		return NULL;
	CFURLRef url = CFURLCopyAbsoluteURL(invocation->url);
	if (!url) {
		CFRelease(archive);
		return NULL;
	}
	// GUESS: Serialize the invocation as a property list of its URL, method and configuration.
	CFDictionarySetValue(archive, CFSTR("URL"), CFURLGetString(url));
	CFDictionarySetValue(archive, CFSTR("Method"), invocation->name);
	CFDictionarySetValue(archive, CFSTR("Protocol"), kWSXMLRPCProtocol);
	CFArrayRef order;
	CFDictionaryRef params = WSMethodInvocationCopyParameters(invocation, &order);
	if (params) CFDictionarySetValue(archive, CFSTR("Parameters"), params);
	if (order) CFDictionarySetValue(archive, CFSTR("Order"), order);
	pthread_mutex_lock(&stateLock);
	CFDictionaryRef properties = CFDictionaryCreateCopy(NULL, invocation->protocol->properties);
	pthread_mutex_unlock(&stateLock);
	if (properties) CFDictionarySetValue(archive, CFSTR("Properties"), properties);
	CFDataRef result = CFPropertyListCreateData(NULL, archive, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	if (properties) CFRelease(properties);
	if (params) CFRelease(params);
	if (order) CFRelease(order);
	CFRelease(url);
	CFRelease(archive);
	return result;
}

static void restoreProperty(const void* key, const void* value, void* data)
{
	WSMethodInvocationSetProperty(data, key, value);
}

WSMethodInvocationRef WSMethodInvocationCreateFromSerialization(CFDataRef contract)
{
	if (!hasType(contract, CFDataGetTypeID()))
		return NULL;
	CFPropertyListRef archive = CFPropertyListCreateWithData(NULL, contract, kCFPropertyListImmutable, NULL, NULL);
	if (!hasType(archive, CFDictionaryGetTypeID())) {
		if (archive) CFRelease(archive);
		return NULL;
	}
	CFStringRef urlString = CFDictionaryGetValue(archive, CFSTR("URL"));
	CFURLRef url = hasType(urlString, CFStringGetTypeID()) ? CFURLCreateWithString(NULL, urlString, NULL) : NULL;
	WSMethodInvocationRef ref = WSMethodInvocationCreate(url, CFDictionaryGetValue(archive, CFSTR("Method")),
		CFDictionaryGetValue(archive, CFSTR("Protocol")));
	if (ref) {
		WSMethodInvocationSetParameters(ref, CFDictionaryGetValue(archive, CFSTR("Parameters")),
			CFDictionaryGetValue(archive, CFSTR("Order")));
		CFDictionaryRef properties = CFDictionaryGetValue(archive, CFSTR("Properties"));
		if (hasType(properties, CFDictionaryGetTypeID()))
			CFDictionaryApplyFunction(properties, restoreProperty, ref);
	}
	if (url) CFRelease(url);
	CFRelease(archive);
	return ref;
}

Boolean WSMethodResultIsFault(CFDictionaryRef result)
{
	return hasType(result, CFDictionaryGetTypeID()) && CFDictionaryContainsKey(result, kWSFaultCode);
}

static CFDictionaryRef makeFault(int status, CFStringRef message)
{
	CFNumberRef code = CFNumberCreate(NULL, kCFNumberIntType, &status);
	if (!code)
		return NULL;
	const void* keys[] = { kWSFaultCode, kWSFaultString };
	const void* values[] = { code, message };
	CFDictionaryRef result = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(code);
	return result;
}

static CFDataRef sendDocument(CFURLRef url, CFDataRef document)
{
	CFHTTPMessageRef request = CFHTTPMessageCreateRequest(NULL, CFSTR("POST"), url, kCFHTTPVersion1_1);
	if (!request)
		return NULL;
	CFHTTPMessageSetHeaderFieldValue(request, CFSTR("Content-Type"), CFSTR("text/xml; charset=utf-8"));
	CFHTTPMessageSetBody(request, document);
	CFReadStreamRef stream = CFReadStreamCreateForHTTPRequest(NULL, request);
	CFRelease(request);
	if (!stream)
		return NULL;
	CFMutableDataRef data = NULL;
	if (CFReadStreamOpen(stream)) {
		data = CFDataCreateMutable(NULL, 0);
		UInt8 bytes[4096];
		CFIndex count = 0;
		const CFIndex limit = 16 * 1024 * 1024;
		while (data && (count = CFReadStreamRead(stream, bytes, sizeof(bytes))) > 0) {
			if (count > limit - CFDataGetLength(data)) {
				count = -1;
				break;
			}
			CFDataAppendBytes(data, bytes, count);
		}
		if (data && count < 0) {
			CFRelease(data);
			data = NULL;
		}
		CFReadStreamClose(stream);
	}
	CFRelease(stream);
	return data;
}

CFDictionaryRef WSMethodInvocationInvoke(WSMethodInvocationRef invocation)
{
	if (!hasType(invocation, WSMethodInvocationGetTypeID()))
		return NULL;
	CFStringRef scheme = CFURLCopyScheme(invocation->url);
	Boolean web = scheme && (CFStringCompare(scheme, CFSTR("http"), kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
		CFStringCompare(scheme, CFSTR("https"), kCFCompareCaseInsensitive) == kCFCompareEqualTo);
	if (scheme) CFRelease(scheme);
	if (!web)
		return makeFault(errWSTransportError, CFSTR("Unsupported URL scheme."));
	CFArrayRef order;
	CFDictionaryRef params = WSMethodInvocationCopyParameters(invocation, &order);
	CFDataRef request = WSProtocolHandlerCopyRequestDocument(invocation->protocol, invocation->name, params, order, NULL);
	if (params) CFRelease(params);
	if (order) CFRelease(order);
	if (!request)
		return makeFault(errWSInternalError, CFSTR("The request could not be serialized."));
	CFDataRef reply = sendDocument(invocation->url, request);
	CFRelease(request);
	if (!reply)
		return makeFault(errWSTransportError, CFSTR("The request could not be delivered."));
	CFDictionaryRef result = WSProtocolHandlerCopyReplyDictionary(invocation->protocol, invocation->name, reply);
	CFRelease(reply);
	return result ? result : makeFault(errWSParseError, CFSTR("Invalid XML-RPC reply."));
}

void WSMethodInvocationSetCallBack(WSMethodInvocationRef invocation, WSMethodInvocationCallBackProcPtr clientCB,
	WSClientContext* context)
{
	if (!hasType(invocation, WSMethodInvocationGetTypeID()))
		return;
	WSHook* next = makeHook(NULL, (WSFunction) clientCB, NULL, context);
	if (clientCB && !next)
		return;
	pthread_mutex_lock(&stateLock);
	WSHook* old = invocation->callback;
	invocation->callback = next;
	pthread_mutex_unlock(&stateLock);
	releaseHook(old);
}

static const void* retainJob(const void* object)
{
	WSJob* job = (WSJob*) object;
	__sync_add_and_fetch(&job->owners, 1);
	return job;
}

static void releaseJob(const void* object)
{
	WSJob* job = (WSJob*) object;
	if (__sync_sub_and_fetch(&job->owners, 1))
		return;
	CFRelease(job->invocation);
	CFRelease(job->runLoop);
	CFRelease(job->mode);
	if (job->result) CFRelease(job->result);
	free(job);
}

static void removeJob(WSJob* job)
{
	for (WSJob** link = &job->invocation->jobs; *link; link = &(*link)->next) {
		if (*link == job) {
			*link = job->next;
			return;
		}
	}
}

static void finishJob(void* object)
{
	WSJob* job = object;
	pthread_mutex_lock(&stateLock);
	CFRunLoopSourceRef source = job->source;
	job->source = NULL;
	removeJob(job);
	WSHook* callback = source ? retainHook(job->invocation->callback) : NULL;
	pthread_mutex_unlock(&stateLock);
	if (callback) {
		((WSMethodInvocationCallBackProcPtr) callback->function)(job->invocation, callback->context.info, job->result);
		releaseHook(callback);
	}
	if (source) {
		CFRunLoopSourceInvalidate(source);
		CFRelease(source);
	}
}

static void* runJob(void* object)
{
	WSJob* job = object;
	CFDictionaryRef result = WSMethodInvocationInvoke(job->invocation);
	pthread_mutex_lock(&stateLock);
	job->result = result;
	if (job->source) {
		CFRunLoopSourceSignal(job->source);
		CFRunLoopWakeUp(job->runLoop);
	}
	pthread_mutex_unlock(&stateLock);
	releaseJob(job);
	return NULL;
}

void WSMethodInvocationScheduleWithRunLoop(WSMethodInvocationRef invocation, CFRunLoopRef runLoop, CFStringRef runLoopMode)
{
	if (!hasType(invocation, WSMethodInvocationGetTypeID()) || !runLoop || !hasType(runLoopMode, CFStringGetTypeID()))
		return;
	WSJob* job = calloc(1, sizeof(*job));
	if (!job)
		return;
	job->owners = 1;
	job->invocation = (WSMethodInvocationRef) CFRetain(invocation);
	job->runLoop = (CFRunLoopRef) CFRetain(runLoop);
	job->mode = (CFStringRef) CFRetain(runLoopMode);
	CFRunLoopSourceContext context = { .info = job, .retain = retainJob, .release = releaseJob, .perform = finishJob };
	job->source = CFRunLoopSourceCreate(NULL, 0, &context);
	if (!job->source) {
		releaseJob(job);
		return;
	}
	pthread_mutex_lock(&stateLock);
	job->next = invocation->jobs;
	invocation->jobs = job;
	CFRunLoopAddSource(runLoop, job->source, runLoopMode);
	pthread_t thread;
	int error = pthread_create(&thread, NULL, runJob, job);
	pthread_mutex_unlock(&stateLock);
	if (!error) {
		pthread_detach(thread);
	} else {
		WSMethodInvocationUnscheduleFromRunLoop(invocation, runLoop, runLoopMode);
		releaseJob(job);
	}
}

void WSMethodInvocationUnscheduleFromRunLoop(WSMethodInvocationRef invocation, CFRunLoopRef runLoop, CFStringRef runLoopMode)
{
	if (!hasType(invocation, WSMethodInvocationGetTypeID()) || !runLoop || !hasType(runLoopMode, CFStringGetTypeID()))
		return;
	pthread_mutex_lock(&stateLock);
	WSJob* job = invocation->jobs;
	while (job && (job->runLoop != runLoop || !CFEqual(job->mode, runLoopMode)))
		job = job->next;
	CFRunLoopSourceRef source = job ? job->source : NULL;
	if (job) {
		removeJob(job);
		job->source = NULL;
	}
	pthread_mutex_unlock(&stateLock);
	if (source) {
		CFRunLoopSourceInvalidate(source);
		CFRelease(source);
	}
}

void WSMethodInvocationAddSerializationOverride(WSMethodInvocationRef invocation, CFTypeID objType,
	WSMethodInvocationSerializationProcPtr serializationProc, WSClientContext* context)
{
	if (hasType(invocation, WSMethodInvocationGetTypeID()))
		setHook(invocation->protocol, typeKey(objType), (WSFunction) serializationProc, invocation, context);
}

void WSMethodInvocationAddDeserializationOverride(WSMethodInvocationRef invocation, CFStringRef typeNamespace,
	CFStringRef typeName, WSMethodInvocationDeserializationProcPtr deserializationProc, WSClientContext* context)
{
	if (hasType(invocation, WSMethodInvocationGetTypeID()))
		setHook(invocation->protocol, xmlKey(typeNamespace, typeName), (WSFunction) deserializationProc, invocation, context);
}
