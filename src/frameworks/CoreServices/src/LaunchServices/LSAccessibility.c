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
#include <LaunchServices/LaunchServicesPriv.h>
#include <CarbonCore/MacErrors.h>
#include "LSDMachProtocol.h"

void _LSCheckInAccessibilityPort(mach_port_t port)
{
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetString(request, LSD_KEY_OP, LSD_OP_AX_CHECKIN);
	lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, port, MACH_MSG_TYPE_MAKE_SEND, 0, NULL);
	CFRelease(request);
}

OSStatus _LSCopyAccessibilityPort(pid_t pid, CFTimeInterval timeout, mach_port_t* outPort, UInt32* outPIDVersion)
{
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetString(request, LSD_KEY_OP, LSD_OP_AX_LOOKUP);
	lsdMachSetInt64(request, LSD_KEY_PID, pid);
	int64_t milliseconds = timeout > 0.001 ? (int64_t) (timeout * 1000) : 1;
	CFDictionaryRef answer = lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, MACH_PORT_NULL, 0,
		milliseconds, outPort);
	CFRelease(request);
	if (answer == NULL)
		return procNotFound;
	*outPIDVersion = (UInt32) lsdMachGetInt64(answer, LSD_KEY_PID_VERSION);
	CFRelease(answer);
	// A port that died on the way arrives as MACH_PORT_DEAD
	return MACH_PORT_VALID(*outPort) ? noErr : procNotFound;
}
