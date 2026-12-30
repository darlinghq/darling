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

#ifndef _SecurityHI_KeychainHI_H_
#define _SecurityHI_KeychainHI_H_

#include <OSServices/KeychainCore.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

OSStatus KCAddAppleSharePassword(AFPServerSignature* serverSignature, StringPtr serverAddress,
	StringPtr serverName, StringPtr volumeName, StringPtr accountName, UInt32 passwordLength, const void* passwordData, KCItemRef* item);
OSStatus KCAddInternetPassword(StringPtr serverName, StringPtr securityDomain, StringPtr accountName,
	UInt16 port, OSType protocol, OSType authType, UInt32 passwordLength, const void* passwordData, KCItemRef* item);
OSStatus KCAddInternetPasswordWithPath(StringPtr serverName, StringPtr securityDomain,
	StringPtr accountName, StringPtr path, UInt16 port, OSType protocol, OSType authType, UInt32 passwordLength, const void* passwordData, KCItemRef* item);
OSStatus KCAddGenericPassword(StringPtr serviceName, StringPtr accountName, UInt32 passwordLength,
	const void* passwordData, KCItemRef* item);
OSStatus KCAddItem(KCItemRef item);
OSStatus KCUnlock(KCRef keychain, StringPtr password);
OSStatus KCCreateKeychain(StringPtr password, KCRef* keychain);
OSStatus KCChangeSettings(KCRef keychain);
OSStatus kcunlock(KCRef keychain, const char* password);
OSStatus kccreatekeychain(const char* password, KCRef* keychain);
OSStatus kcaddapplesharepassword(AFPServerSignature* serverSignature, const char* serverAddress,
	const char* serverName, const char* volumeName, const char* accountName, UInt32 passwordLength, const void* passwordData, KCItemRef* item);
OSStatus kcaddinternetpassword(const char* serverName, const char* securityDomain,
	const char* accountName, UInt16 port, OSType protocol, OSType authType, UInt32 passwordLength, const void* passwordData, KCItemRef* item);
OSStatus kcaddinternetpasswordwithpath(const char* serverName, const char* securityDomain,
	const char* accountName, const char* path, UInt16 port, OSType protocol, OSType authType, UInt32 passwordLength, const void* passwordData, KCItemRef* item);
OSStatus kcaddgenericpassword(const char* serviceName, const char* accountName, UInt32 passwordLength,
	const void* passwordData, KCItemRef* item);

#ifdef __cplusplus
}
#endif
#endif

#endif
