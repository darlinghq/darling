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

#include <WebServicesCore/WebServicesCore.h>

// String values from a black-box probe on macOS 26.1 (public symbols, dlsym/NSLog).
// Test: tests/src/webservicescore_constants.c
const CFStringRef kWSSOAPStyleDoc = CFSTR("doc");
const CFStringRef kWSSOAPStyleRPC = CFSTR("rpc");
const CFStringRef kWSSOAPBodyEncodingStyle = CFSTR("/WSSOAPBodyEncodingStyle");
const CFStringRef kWSSOAPMethodNamespaceURI = CFSTR("/WSSOAPMethodNamespaceURI");
const CFStringRef kWSSOAP1999Protocol = CFSTR("SOAP-1999");
const CFStringRef kWSSOAP2001Protocol = CFSTR("SOAP-2001");
const CFStringRef kWSXMLRPCProtocol = CFSTR("XML-RPC");
const CFStringRef kWSMethodInvocationResult = CFSTR("/Result");
const CFStringRef kWSFaultString = CFSTR("/FaultString");
const CFStringRef kWSFaultCode = CFSTR("/FaultCode");
const CFStringRef kWSFaultExtra = CFSTR("/FaultExtra");
// Black-box observation on Mac OS X 10.14.4.
const CFStringRef kWSHTTPMessage = CFSTR("/kWSHTTPMessage");
