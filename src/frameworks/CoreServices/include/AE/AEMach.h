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

#ifndef __AE_MACH_H__
#define __AE_MACH_H__

#include <AE/AEDataModel.h>
#include <mach/message.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	keyReplyPortAttr = 'repp',
	typeReplyPortAttr = keyReplyPortAttr,
};

mach_port_t AEGetRegisteredMachPort(void) __OSX_AVAILABLE_STARTING(__MAC_10_0, __IPHONE_NA);
OSStatus AEDecodeMessage(mach_msg_header_t *header, AppleEvent *event, AppleEvent *reply);
OSStatus AEProcessMessage(mach_msg_header_t *header) __OSX_AVAILABLE_STARTING(__MAC_10_0, __IPHONE_NA);

#ifdef __cplusplus
}
#endif

#endif
