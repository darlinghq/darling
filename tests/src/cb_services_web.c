/* Copyright (C) 2026 Lubos Dolezel */

#include <CFNetwork/CFNetDiagnostics.h>
#include <WebServicesCore/WebServicesCore.h>
#undef NDEBUG
#include <assert.h>
#include <string.h>

static void testDiagnostics(void)
{
	CFURLRef url = CFURLCreateWithString(NULL, CFSTR("http://127.0.0.1:1"), NULL);
	CFNetDiagnosticRef fromURL = CFNetDiagnosticCreateWithURL(NULL, url);
	assert(fromURL);
	CFReadStreamRef input = CFReadStreamCreateWithBytesNoCopy(NULL, (const UInt8*) "a", 1, kCFAllocatorNull);
	CFNetDiagnosticRef fromStream = CFNetDiagnosticCreateWithStreams(NULL, input, NULL);
	assert(fromStream);
	CFNetDiagnosticSetName(fromStream, CFSTR("Local stream"));
	CFStringRef text = NULL;
	CFNetDiagnosticStatus status = CFNetDiagnosticCopyNetworkStatusPassively(fromStream, &text);
	assert(status == kCFNetDiagnosticConnectionUp);
	if (text) CFRelease(text);
#ifdef DARLING
	assert(CFNetDiagnosticDiagnoseProblemInteractively(fromURL) == kCFNetDiagnosticErr);
#endif
	CFRelease(fromStream);
	CFRelease(input);
	CFRelease(fromURL);
	CFRelease(url);
}

static CFStringRef writeProtocol(WSProtocolHandlerRef protocol, CFTypeRef value, void* context)
{
	assert(protocol && value == kCFBooleanTrue && context);
	return (CFStringRef) CFRetain(CFSTR("<boolean>1</boolean>"));
}

static CFTypeRef readProtocol(WSProtocolHandlerRef protocol, CFXMLTreeRef root, CFXMLTreeRef node, void* context)
{
	assert(protocol && root && node && context);
	return CFRetain(kCFBooleanTrue);
}

static CFStringRef writeInvocation(WSMethodInvocationRef invocation, CFTypeRef value, void* context)
{
	assert(invocation && value && context);
	return (CFStringRef) CFRetain(CFSTR("<string>value</string>"));
}

static CFTypeRef readInvocation(WSMethodInvocationRef invocation, CFXMLTreeRef root, CFXMLTreeRef node, void* context)
{
	assert(invocation && root && node && context);
	return CFRetain(CFSTR("value"));
}

static void completed(WSMethodInvocationRef invocation, void* info, CFDictionaryRef result)
{
	assert(invocation && WSMethodResultIsFault(result));
	*(Boolean*) info = true;
}

static void testWebServices(void)
{
	assert(WSGetWSTypeIDFromCFType(CFSTR("text")) == eWSStringType);
	assert(WSGetCFTypeIDFromWSTypeID(eWSIntegerType) == CFNumberGetTypeID());
	assert(WSGetCFTypeIDFromWSTypeID(eWSDoubleType) == CFNumberGetTypeID());

	WSProtocolHandlerRef protocol = WSProtocolHandlerCreate(NULL, kWSXMLRPCProtocol);
	assert(protocol && CFGetTypeID(protocol) == WSProtocolHandlerGetTypeID());
	assert(WSProtocolHandlerCreate(NULL, CFSTR("unknown")) == NULL);
	WSProtocolHandlerSetProperty(protocol, CFSTR("Property"), CFSTR("Value"));
	CFTypeRef value = WSProtocolHandlerCopyProperty(protocol, CFSTR("Property"));
	assert(value && CFEqual(value, CFSTR("Value")));
	CFRelease(value);

	Boolean called = false;
	WSClientContext context = { 0, &called, NULL, NULL, NULL };
	WSProtocolHandlerSetSerializationOverride(protocol, CFBooleanGetTypeID(), writeProtocol, &context);
	WSProtocolHandlerSetDeserializationOverride(protocol, NULL, CFSTR("boolean"), readProtocol, &context);
	CFDataRef reply = WSProtocolHandlerCopyReplyDocument(protocol, NULL, kCFBooleanTrue);
	assert(reply);
	CFDictionaryRef result = WSProtocolHandlerCopyReplyDictionary(protocol, CFSTR("method"), reply);
	assert(result && !WSMethodResultIsFault(result) && CFDictionaryGetValue(result, kWSMethodInvocationResult));
	CFRelease(result);
	CFRelease(reply);

	int error = 19;
	CFNumberRef code = CFNumberCreate(NULL, kCFNumberIntType, &error);
	const void* faultKeys[] = { kWSFaultCode, kWSFaultString };
	const void* faultValues[] = { code, CFSTR("Fault") };
	CFDictionaryRef fault = CFDictionaryCreate(NULL, faultKeys, faultValues, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	reply = WSProtocolHandlerCopyFaultDocument(protocol, NULL, fault);
	assert(reply);
	result = WSProtocolHandlerCopyReplyDictionary(protocol, CFSTR("method"), reply);
	assert(result && WSMethodResultIsFault(result));
	CFRelease(result);
	CFRelease(reply);
	CFRelease(fault);
	CFRelease(code);

	const void* key = CFSTR("item");
	const void* argument = CFSTR("text&value");
	CFDictionaryRef params = CFDictionaryCreate(NULL, &key, &argument, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFArrayRef order = CFArrayCreate(NULL, &key, 1, &kCFTypeArrayCallBacks);
	CFDataRef request = WSProtocolHandlerCopyRequestDocument(protocol, CFSTR("method"), params, order, NULL);
	assert(request);
	result = WSProtocolHandlerCopyRequestDictionary(protocol, request);
	assert(result && CFEqual(CFDictionaryGetValue(result, kWSMethodName), CFSTR("method")));
	CFDictionaryRef arguments = CFDictionaryGetValue(result, kWSMethodParameters);
	assert(arguments && CFDictionaryGetValue(arguments, CFSTR("anon0")));
	SInt32 encoding = 0;
	CFNumberRef number = CFDictionaryGetValue(result, CFSTR("/WSTextEncoding"));
	assert(number && CFNumberGetValue(number, kCFNumberSInt32Type, &encoding) && encoding == kCFStringEncodingUTF8);
	CFRelease(result);
	CFRelease(request);
	CFRelease(protocol);

	CFURLRef url = CFURLCreateWithString(NULL, CFSTR("file:///"), NULL);
	WSMethodInvocationRef invocation = WSMethodInvocationCreate(url, CFSTR("method"), kWSXMLRPCProtocol);
	assert(invocation && CFGetTypeID(invocation) == WSMethodInvocationGetTypeID());
	WSMethodInvocationSetParameters(invocation, params, order);
	WSMethodInvocationSetProperty(invocation, CFSTR("Property"), CFSTR("Value"));
	value = WSMethodInvocationCopyProperty(invocation, CFSTR("Property"));
	assert(value && CFEqual(value, CFSTR("Value")));
	CFRelease(value);
	CFArrayRef copiedOrder;
	result = WSMethodInvocationCopyParameters(invocation, &copiedOrder);
	assert(result && CFEqual(result, params) && CFEqual(copiedOrder, order));
	CFRelease(result);
	CFRelease(copiedOrder);
	CFDataRef data = WSMethodInvocationCopySerialization(invocation);
	assert(data && CFDataGetLength(data) > 5 && memcmp(CFDataGetBytePtr(data), "<?xml", 5) == 0);
	CFDictionaryRef archive = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
	assert(archive && CFEqual(CFDictionaryGetValue(archive, CFSTR("MethodName")), CFSTR("method")));
	assert(CFEqual(CFDictionaryGetValue(archive, CFSTR("ProtocolType")), CFSTR("XML-RPC")));
	assert(CFDictionaryGetValue(archive, CFSTR("ServiceURL")) && CFDictionaryGetValue(archive, CFSTR("ParamValues")));
	assert(CFDictionaryGetValue(archive, CFSTR("ParamOrder")) && CFDictionaryGetValue(archive, CFSTR("Properties")));
	CFRelease(archive);
	WSMethodInvocationRef copy = WSMethodInvocationCreateFromSerialization(data);
	assert(copy);
	CFRelease(copy);
	CFRelease(data);
	WSMethodInvocationAddSerializationOverride(invocation, CFStringGetTypeID(), writeInvocation, &context);
	WSMethodInvocationAddDeserializationOverride(invocation, NULL, CFSTR("string"), readInvocation, &context);
	result = WSMethodInvocationInvoke(invocation);
	assert(result && WSMethodResultIsFault(result));
	CFRelease(result);
	WSMethodInvocationSetCallBack(invocation, completed, &context);
	WSMethodInvocationScheduleWithRunLoop(invocation, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	for (int attempt = 0; attempt < 20 && !called; ++attempt)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, true);
	assert(called);
	WSMethodInvocationUnscheduleFromRunLoop(invocation, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	CFRelease(invocation);
	CFRelease(url);
	CFRelease(params);
	CFRelease(order);
}

int main(void)
{
	testDiagnostics();
	testWebServices();
	return 0;
}
