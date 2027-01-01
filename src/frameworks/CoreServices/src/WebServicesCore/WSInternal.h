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

#ifndef _WSINTERNAL_H_
#define _WSINTERNAL_H_

#include <WebServicesCore/WebServicesCore.h>

typedef CFStringRef (*WSWriteOverride)(CFTypeRef obj, void* info);
typedef CFTypeRef (*WSReadOverride)(CFXMLTreeRef root, CFXMLTreeRef node, void* info);

typedef struct WSCodec {
	WSWriteOverride write;
	WSReadOverride read;
	void* info;
} WSCodec;

__attribute__((visibility("hidden"))) CFDataRef WSXMLRPCRequest(CFStringRef method, CFDictionaryRef parameters,
	CFArrayRef order, const WSCodec* codec);
__attribute__((visibility("hidden"))) CFDataRef WSXMLRPCReply(CFTypeRef value, Boolean fault, const WSCodec* codec);
__attribute__((visibility("hidden"))) CFDictionaryRef WSXMLRPCParse(CFDataRef data, Boolean reply, const WSCodec* codec);

#endif
