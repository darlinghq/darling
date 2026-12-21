// CFLAGS: -framework CoreFoundation -framework CoreServices
//
// WebServicesCore SOAP and XML-RPC constants (WSMethodInvocation.h). Values from a black-box probe
// on macOS 26.1 (public symbols, dlsym/NSLog). Prints OK or the failures.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;

#define CHECK(name, expected) do { \
	if (!CFEqual(name, CFSTR(expected))) { \
		printf("FAIL: " #name "\n"); \
		failures++; \
	} \
} while (0)

int main(void)
{
	CHECK(kWSSOAPStyleDoc, "doc");
	CHECK(kWSSOAPStyleRPC, "rpc");
	CHECK(kWSSOAPBodyEncodingStyle, "/WSSOAPBodyEncodingStyle");
	CHECK(kWSSOAPMethodNamespaceURI, "/WSSOAPMethodNamespaceURI");
	CHECK(kWSSOAP1999Protocol, "SOAP-1999");
	CHECK(kWSSOAP2001Protocol, "SOAP-2001");
	CHECK(kWSXMLRPCProtocol, "XML-RPC");
	CHECK(kWSMethodInvocationResult, "/Result");
	CHECK(kWSFaultString, "/FaultString");
	CHECK(kWSFaultCode, "/FaultCode");
	CHECK(kWSFaultExtra, "/FaultExtra");
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
