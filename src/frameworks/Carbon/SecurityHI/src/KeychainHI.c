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

#include <SecurityHI/KeychainHI.h>

#if !__LP64__
#include <CarbonCore/MacErrors.h>
#include <Security/SecKeychain.h>
#include <dlfcn.h>
#include <pthread.h>
#include <string.h>

typedef struct {
	const void* bytes;
	UInt32 length;
} PasswordString;

static void* security;

static void openSecurity(void)
{
	security = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY | RTLD_LOCAL);
}

static void* securityFunction(const char* name)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, openSecurity);
	return security ? dlsym(security, name) : NULL;
}

static PasswordString pascalString(StringPtr text)
{
	return text ? (PasswordString) { text + 1, text[0] } : (PasswordString) { 0 };
}

static PasswordString cString(const char* text)
{
	return text ? (PasswordString) { text, strlen(text) } : (PasswordString) { 0 };
}

extern OSStatus _KCAddNewItem(KCItemRef item);

OSStatus KCAddItem(KCItemRef item)
{
	KCRef keychain;
	OSStatus status = KCGetKeychain(item, &keychain);
	if (status == noErr) {
		KCReleaseKeychain(&keychain);
		return errKCDuplicateItem;
	}
	return status == errKCDataNotAvailable ? _KCAddNewItem(item) : status;
}

static OSStatus addGeneric(PasswordString service, PasswordString account, UInt32 length,
	const void* password, KCItemRef* item)
{
	if (item)
		*item = NULL;
	if (length && !password)
		return paramErr;
	__typeof__(&SecKeychainAddGenericPassword) add = securityFunction("SecKeychainAddGenericPassword");
	return add ? add(NULL, service.length, service.bytes, account.length, account.bytes, length, password, item) :
		errKCNotAvailable;
}

OSStatus KCAddGenericPassword(StringPtr service, StringPtr account, UInt32 length,
	const void* password, KCItemRef* item)
{
	return addGeneric(pascalString(service), pascalString(account), length, password, item);
}

OSStatus kcaddgenericpassword(const char* service, const char* account, UInt32 length,
	const void* password, KCItemRef* item)
{
	return addGeneric(cString(service), cString(account), length, password, item);
}

static OSStatus addInternet(PasswordString server, PasswordString domain, PasswordString account,
	PasswordString path, UInt16 port, OSType protocol, OSType authType, UInt32 length, const void* password,
	KCItemRef* item)
{
	if (item)
		*item = NULL;
	if (length && !password)
		return paramErr;
	__typeof__(&SecKeychainAddInternetPassword) add = securityFunction("SecKeychainAddInternetPassword");
	return add ? add(NULL, server.length, server.bytes, domain.length, domain.bytes, account.length,
		account.bytes, path.length, path.bytes, port, protocol, authType, length, password, item) : errKCNotAvailable;
}

OSStatus KCAddInternetPasswordWithPath(StringPtr server, StringPtr domain, StringPtr account, StringPtr path,
	UInt16 port, OSType protocol, OSType authType, UInt32 length, const void* password, KCItemRef* item)
{
	return addInternet(pascalString(server), pascalString(domain), pascalString(account), pascalString(path),
		port, protocol, authType, length, password, item);
}

OSStatus KCAddInternetPassword(StringPtr server, StringPtr domain, StringPtr account, UInt16 port,
	OSType protocol, OSType authType, UInt32 length, const void* password, KCItemRef* item)
{
	return KCAddInternetPasswordWithPath(server, domain, account, NULL, port, protocol, authType, length, password, item);
}

OSStatus kcaddinternetpasswordwithpath(const char* server, const char* domain, const char* account,
	const char* path, UInt16 port, OSType protocol, OSType authType, UInt32 length, const void* password, KCItemRef* item)
{
	return addInternet(cString(server), cString(domain), cString(account), cString(path),
		port, protocol, authType, length, password, item);
}

OSStatus kcaddinternetpassword(const char* server, const char* domain, const char* account, UInt16 port,
	OSType protocol, OSType authType, UInt32 length, const void* password, KCItemRef* item)
{
	return kcaddinternetpasswordwithpath(server, domain, account, NULL, port, protocol, authType, length, password, item);
}

static OSStatus addAppleShare(AFPServerSignature* signature, PasswordString address, PasswordString server,
	PasswordString volume, PasswordString account, UInt32 length, const void* password, KCItemRef* item)
{
	if (item)
		*item = NULL;
	KCItemRef ref;
	OSStatus status = KCNewItem(kAppleSharePasswordKCItemClass, 0, length, password, &ref);
	if (status != noErr)
		return status;
	KCAttribute attrs[] = {
		{ kSignatureKCItemAttr, signature ? sizeof(*signature) : 0, signature },
		{ kAddressKCItemAttr, address.length, (void*) address.bytes },
		{ kServerKCItemAttr, server.length, (void*) server.bytes },
		{ kVolumeKCItemAttr, volume.length, (void*) volume.bytes },
		{ kAccountKCItemAttr, account.length, (void*) account.bytes },
	};
	for (size_t i = 0; i < sizeof(attrs) / sizeof(*attrs) && status == noErr; ++i)
		if (attrs[i].data)
			status = KCSetAttribute(ref, &attrs[i]);
	if (status == noErr)
		status = KCAddItem(ref);
	if (item && status == noErr)
		*item = ref;
	else
		KCReleaseItem(&ref);
	return status;
}

OSStatus KCAddAppleSharePassword(AFPServerSignature* signature, StringPtr address, StringPtr server,
	StringPtr volume, StringPtr account, UInt32 length, const void* password, KCItemRef* item)
{
	return addAppleShare(signature, pascalString(address), pascalString(server), pascalString(volume),
		pascalString(account), length, password, item);
}

OSStatus kcaddapplesharepassword(AFPServerSignature* signature, const char* address, const char* server,
	const char* volume, const char* account, UInt32 length, const void* password, KCItemRef* item)
{
	return addAppleShare(signature, cString(address), cString(server), cString(volume), cString(account),
		length, password, item);
}

static OSStatus unlock(KCRef keychain, PasswordString password)
{
	__typeof__(&SecKeychainUnlock) call = securityFunction("SecKeychainUnlock");
	return call ? call(keychain, password.length, password.bytes, password.bytes != NULL) : errKCNotAvailable;
}

OSStatus KCUnlock(KCRef keychain, StringPtr password)
{
	return unlock(keychain, pascalString(password));
}

OSStatus kcunlock(KCRef keychain, const char* password)
{
	return unlock(keychain, cString(password));
}

OSStatus KCCreateKeychain(StringPtr password, KCRef* keychain)
{
	if (!keychain)
		return paramErr;
	*keychain = NULL;
	// The legacy file chooser for keychain creation is unavailable.
	return errKCNotAvailable;
}

OSStatus kccreatekeychain(const char* password, KCRef* keychain)
{
	return KCCreateKeychain(NULL, keychain);
}

OSStatus KCChangeSettings(KCRef keychain)
{
	// Darling has no legacy keychain settings dialog.
	return errKCNotAvailable;
}

#endif
