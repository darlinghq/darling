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

#include <OSServices/KeychainCore.h>

#if !__LP64__

#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CoreFoundation/CoreFoundation.h>
#include <Security/SecKeychain.h>
#include <Security/SecKeychainItem.h>
#include <Security/SecKeychainSearch.h>
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <string.h>

static void* securityFramework;

static void openSecurityFramework(void)
{
	securityFramework = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY | RTLD_LOCAL);
}

static void* loadSecurity(const char* symbol)
{
	// Older slices provide only part of the Security keychain interface.
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, openSecurityFramework);
	return securityFramework ? dlsym(securityFramework, symbol) : NULL;
}

#define SECURITY_FUNCTION(name) __typeof__(&name) name = loadSecurity(#name)

OSStatus KCSetInteractionAllowed(Boolean state)
{
	SECURITY_FUNCTION(SecKeychainSetUserInteractionAllowed);
	return SecKeychainSetUserInteractionAllowed ? SecKeychainSetUserInteractionAllowed(state) : errKCNotAvailable;
}

Boolean KCIsInteractionAllowed(void)
{
	Boolean allowed = false;
	SECURITY_FUNCTION(SecKeychainGetUserInteractionAllowed);
	if (SecKeychainGetUserInteractionAllowed)
		SecKeychainGetUserInteractionAllowed(&allowed);
	return allowed;
}

static OSStatus openKeychain(const FSRef* ref, KCRef* keychain)
{
	SECURITY_FUNCTION(SecKeychainOpen);
	if (!SecKeychainOpen)
		return errKCNotAvailable;
	UInt8 path[PATH_MAX];
	OSStatus status = FSRefMakePath(ref, path, sizeof(path));
	return status == noErr ? SecKeychainOpen((const char*) path, keychain) : status;
}

OSStatus KCMakeKCRefFromFSSpec(FSSpec* keychainFSSpec, KCRef* keychain)
{
	if (!keychainFSSpec || !keychain)
		return paramErr;
	*keychain = NULL;
	FSRef ref;
	OSStatus status = FSpMakeFSRef(keychainFSSpec, &ref);
	return status == noErr ? openKeychain(&ref, keychain) : status;
}

OSStatus KCMakeKCRefFromAlias(AliasHandle keychainAlias, KCRef* keychain)
{
	if (!keychainAlias || !keychain)
		return paramErr;
	*keychain = NULL;
	FSRef ref;
	Boolean changed;
	OSStatus status = FSResolveAlias(NULL, keychainAlias, &ref, &changed);
	return status == noErr ? openKeychain(&ref, keychain) : status;
}

static OSStatus getKeychainPath(KCRef keychain, char path[PATH_MAX])
{
	SECURITY_FUNCTION(SecKeychainGetPath);
	if (!SecKeychainGetPath)
		return errKCNotAvailable;
	UInt32 length = PATH_MAX;
	OSStatus status = SecKeychainGetPath(keychain, &length, path);
	if (status != noErr)
		return status;
	if (length >= PATH_MAX)
		return errKCBufferTooSmall;
	path[length] = '\0';
	return noErr;
}

OSStatus KCMakeAliasFromKCRef(KCRef keychain, AliasHandle* keychainAlias)
{
	if (!keychainAlias)
		return paramErr;
	*keychainAlias = NULL;
	char path[PATH_MAX];
	OSStatus status = getKeychainPath(keychain, path);
	if (status != noErr)
		return status;
	FSRef ref;
	status = FSPathMakeRef((const UInt8*) path, &ref, NULL);
	return status == noErr ? FSNewAliasMinimal(&ref, keychainAlias) : status;
}

static OSStatus releaseReference(void* slot, CFTypeID type, OSStatus error)
{
	CFTypeRef ref;
	memcpy(&ref, slot, sizeof(ref));
	if (!ref || CFGetTypeID(ref) != type)
		return error;
	CFRelease(ref);
	ref = NULL;
	memcpy(slot, &ref, sizeof(ref));
	return noErr;
}

OSStatus KCReleaseKeychain(KCRef* keychain)
{
	if (!keychain)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainGetTypeID);
	return SecKeychainGetTypeID ? releaseReference(keychain, SecKeychainGetTypeID(), errKCInvalidKeychain) : errKCNotAvailable;
}

OSStatus KCGetDefaultKeychain(KCRef* keychain)
{
	if (!keychain)
		return paramErr;
	*keychain = NULL;
	SECURITY_FUNCTION(SecKeychainCopyDefault);
	return SecKeychainCopyDefault ? SecKeychainCopyDefault(keychain) : errKCNotAvailable;
}

OSStatus KCSetDefaultKeychain(KCRef keychain)
{
	SECURITY_FUNCTION(SecKeychainSetDefault);
	SECURITY_FUNCTION(SecKeychainGetTypeID);
	if (!SecKeychainSetDefault || !SecKeychainGetTypeID)
		return errKCNotAvailable;
	if (keychain && CFGetTypeID(keychain) != SecKeychainGetTypeID())
		return errKCInvalidKeychain;
	return SecKeychainSetDefault(keychain);
}

OSStatus KCGetStatus(KCRef keychain, UInt32* keychainStatus)
{
	if (!keychainStatus)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainGetStatus);
	return SecKeychainGetStatus ? SecKeychainGetStatus(keychain, keychainStatus) : errKCNotAvailable;
}

OSStatus KCGetKeychain(KCItemRef item, KCRef* keychain)
{
	if (!keychain)
		return paramErr;
	*keychain = NULL;
	SECURITY_FUNCTION(SecKeychainItemCopyKeychain);
	return SecKeychainItemCopyKeychain ? SecKeychainItemCopyKeychain(item, keychain) : errKCNotAvailable;
}

static OSStatus copyKeychainName(KCRef keychain, CFStringRef* name)
{
	char path[PATH_MAX];
	OSStatus status = getKeychainPath(keychain, path);
	if (status != noErr)
		return status;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
	if (url == NULL)
		return errKCInvalidKeychain;
	*name = CFURLCopyLastPathComponent(url);
	CFRelease(url);
	return *name ? noErr : errKCInvalidKeychain;
}

OSStatus KCGetKeychainName(KCRef keychain, StringPtr keychainName)
{
	if (!keychainName)
		return paramErr;
	CFStringRef name;
	OSStatus status = copyKeychainName(keychain, &name);
	if (status != noErr)
		return status;
	Boolean converted = CFStringGetPascalString(name, keychainName, sizeof(Str255), CFStringGetSystemEncoding());
	CFRelease(name);
	return converted ? noErr : errKCBufferTooSmall;
}

OSStatus kcgetkeychainname(KCRef keychain, char* keychainName)
{
	if (!keychainName)
		return paramErr;
	CFStringRef name;
	OSStatus status = copyKeychainName(keychain, &name);
	if (status != noErr)
		return status;
	Boolean converted = CFStringGetCString(name, keychainName, sizeof(Str255), CFStringGetSystemEncoding());
	CFRelease(name);
	return converted ? noErr : errKCBufferTooSmall;
}

UInt16 KCCountKeychains(void)
{
	SECURITY_FUNCTION(SecKeychainCopySearchList);
	CFArrayRef list;
	if (!SecKeychainCopySearchList || SecKeychainCopySearchList(&list) != noErr)
		return 0;
	CFIndex count = CFArrayGetCount(list);
	CFRelease(list);
	return count > UINT16_MAX ? UINT16_MAX : (UInt16) count;
}

OSStatus KCGetIndKeychain(UInt16 index, KCRef* keychain)
{
	if (!keychain)
		return paramErr;
	*keychain = NULL;
	if (!index)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainCopySearchList);
	CFArrayRef list;
	OSStatus status = SecKeychainCopySearchList ? SecKeychainCopySearchList(&list) : errKCNotAvailable;
	if (status != noErr)
		return status;
	if (index <= CFArrayGetCount(list))
		*keychain = (KCRef) CFRetain(CFArrayGetValueAtIndex(list, index - 1));
	CFRelease(list);
	return *keychain ? noErr : errKCNoSuchKeychain;
}

KCCallbackUPP NewKCCallbackUPP(KCCallbackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeKCCallbackUPP(KCCallbackUPP userUPP)
{
}

OSStatus InvokeKCCallbackUPP(KCEvent keychainEvent, KCCallbackInfo* info, void* userContext, KCCallbackUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(keychainEvent, info, userContext);
}

typedef struct KCString {
	const char* bytes;
	UInt32 length;
} KCString;

static KCString pascalString(ConstStringPtr string)
{
	return string ? (KCString) { (const char*) string + 1, string[0] } : (KCString) { 0 };
}

static KCString cString(const char* string)
{
	return string ? (KCString) { string, strlen(string) } : (KCString) { 0 };
}

static void clearSecret(void* bytes, UInt32 length)
{
	volatile UInt8* p = bytes;
	while (length--)
		*p++ = 0;
}

static OSStatus copyValue(void* destination, UInt32 capacity, UInt32* actualLength, const void* value, UInt32 length)
{
	if (actualLength)
		*actualLength = length;
	if (destination == NULL)
		return noErr;
	if (capacity < length)
		return errKCBufferTooSmall;
	if (length)
		memcpy(destination, value, length);
	return noErr;
}

OSStatus KCGetData(KCItemRef item, UInt32 maxLength, void* data, UInt32* actualLength)
{
	if (!data && !actualLength)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainItemCopyContent);
	SECURITY_FUNCTION(SecKeychainItemFreeContent);
	if (!SecKeychainItemCopyContent || !SecKeychainItemFreeContent)
		return errKCNotAvailable;

	// Security authorizes the read before the legacy caller sees any bytes or length.
	UInt32 length = 0;
	void* value = NULL;
	OSStatus status = SecKeychainItemCopyContent(item, NULL, NULL, &length, &value);
	if (status != noErr)
		return status;
	if (length && !value)
		return errKCDataNotAvailable;
	status = copyValue(data, maxLength, actualLength, value, length);
	if (value) {
		clearSecret(value, length);
		SecKeychainItemFreeContent(NULL, value);
	}
	return status;
}

static OSStatus finishPasswordLookup(OSStatus status, KCItemRef item, UInt32 maxLength, void* data,
	UInt32* actualLength, KCItemRef* outItem)
{
	if (status != noErr)
		return status;
	if (!item)
		return errKCItemNotFound;
	if (data || actualLength)
		status = KCGetData(item, maxLength, data, actualLength);
	if (status == noErr && outItem)
		*outItem = item;
	else if (item)
		CFRelease(item);
	return status;
}

static OSStatus findGeneric(KCString service, KCString account, UInt32 maxLength, void* data, UInt32* actualLength,
	KCItemRef* outItem)
{
	SECURITY_FUNCTION(SecKeychainFindGenericPassword);
	if (!SecKeychainFindGenericPassword)
		return errKCNotAvailable;
	if (outItem)
		*outItem = NULL;
	KCItemRef item = NULL;
	OSStatus status = SecKeychainFindGenericPassword(NULL, service.length, service.bytes, account.length, account.bytes,
		NULL, NULL, &item);
	return finishPasswordLookup(status, item, maxLength, data, actualLength, outItem);
}

static OSStatus findInternet(KCString server, KCString domain, KCString account, KCString path, UInt16 port,
	OSType protocol, OSType authType, UInt32 maxLength, void* data, UInt32* actualLength, KCItemRef* outItem)
{
	SECURITY_FUNCTION(SecKeychainFindInternetPassword);
	if (!SecKeychainFindInternetPassword)
		return errKCNotAvailable;
	if (outItem)
		*outItem = NULL;
	KCItemRef item = NULL;
	OSStatus status = SecKeychainFindInternetPassword(NULL, server.length, server.bytes, domain.length, domain.bytes,
		account.length, account.bytes, path.length, path.bytes, port, protocol, authType, NULL, NULL, &item);
	return finishPasswordLookup(status, item, maxLength, data, actualLength, outItem);
}

OSStatus KCFindGenericPassword(ConstStringPtr serviceName, ConstStringPtr accountName, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return findGeneric(pascalString(serviceName), pascalString(accountName), maxLength, passwordData, actualLength, item);
}

OSStatus kcfindgenericpassword(const char* serviceName, const char* accountName, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return findGeneric(cString(serviceName), cString(accountName), maxLength, passwordData, actualLength, item);
}

OSStatus KCFindInternetPasswordWithPath(ConstStringPtr serverName, ConstStringPtr securityDomain,
	ConstStringPtr accountName, ConstStringPtr path, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return findInternet(pascalString(serverName), pascalString(securityDomain), pascalString(accountName),
		pascalString(path), port, protocol, authType, maxLength, passwordData, actualLength, item);
}

OSStatus KCFindInternetPassword(ConstStringPtr serverName, ConstStringPtr securityDomain,
	ConstStringPtr accountName, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return KCFindInternetPasswordWithPath(serverName, securityDomain, accountName, NULL, port, protocol, authType,
		maxLength, passwordData, actualLength, item);
}

OSStatus kcfindinternetpasswordwithpath(const char* serverName, const char* securityDomain,
	const char* accountName, const char* path, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return findInternet(cString(serverName), cString(securityDomain), cString(accountName), cString(path),
		port, protocol, authType, maxLength, passwordData, actualLength, item);
}

OSStatus kcfindinternetpassword(const char* serverName, const char* securityDomain,
	const char* accountName, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return kcfindinternetpasswordwithpath(serverName, securityDomain, accountName, NULL, port, protocol, authType,
		maxLength, passwordData, actualLength, item);
}

static void addSearchString(KCAttributeList* list, KCAttrType tag, KCString string)
{
	if (string.bytes)
		list->attr[list->count++] = (KCAttribute) { tag, string.length, (void*) string.bytes };
}

static OSStatus findAppleShare(AFPServerSignature* signature, KCString address, KCString server, KCString volume,
	KCString account, UInt32 maxLength, void* passwordData, UInt32* actualLength, KCItemRef* outItem)
{
	SECURITY_FUNCTION(SecKeychainSearchCreateFromAttributes);
	SECURITY_FUNCTION(SecKeychainSearchCopyNext);
	if (!SecKeychainSearchCreateFromAttributes || !SecKeychainSearchCopyNext)
		return errKCNotAvailable;
	if (outItem)
		*outItem = NULL;
	KCAttribute attributes[5];
	KCAttributeList list = { 0, attributes };
	if (signature)
		list.attr[list.count++] = (KCAttribute) { kSignatureKCItemAttr, sizeof(*signature), signature };
	addSearchString(&list, kAddressKCItemAttr, address);
	addSearchString(&list, kServerKCItemAttr, server);
	addSearchString(&list, kVolumeKCItemAttr, volume);
	addSearchString(&list, kAccountKCItemAttr, account);
	KCSearchRef search;
	OSStatus status = SecKeychainSearchCreateFromAttributes(NULL, kAppleSharePasswordKCItemClass, &list, &search);
	if (status != noErr)
		return status;
	KCItemRef item = NULL;
	status = SecKeychainSearchCopyNext(search, &item);
	CFRelease(search);
	return finishPasswordLookup(status, item, maxLength, passwordData, actualLength, outItem);
}

OSStatus KCFindAppleSharePassword(AFPServerSignature* serverSignature, ConstStringPtr serverAddress,
	ConstStringPtr serverName, ConstStringPtr volumeName, ConstStringPtr accountName, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return findAppleShare(serverSignature, pascalString(serverAddress), pascalString(serverName),
		pascalString(volumeName), pascalString(accountName), maxLength, passwordData, actualLength, item);
}

OSStatus kcfindapplesharepassword(AFPServerSignature* serverSignature, const char* serverAddress,
	const char* serverName, const char* volumeName, const char* accountName, UInt32 maxLength,
	void* passwordData, UInt32* actualLength, KCItemRef* item)
{
	return findAppleShare(serverSignature, cString(serverAddress), cString(serverName), cString(volumeName),
		cString(accountName), maxLength, passwordData, actualLength, item);
}

OSStatus KCAddCallback(KCCallbackUPP callbackProc, KCEventMask eventMask, void* userContext)
{
	// Security callbacks lack the classic process and event records.
	return callbackProc ? errKCNotAvailable : paramErr;
}

OSStatus KCRemoveCallback(KCCallbackUPP callbackProc)
{
	return callbackProc ? errKCNotAvailable : paramErr;
}

OSStatus KCNewItem(KCItemClass itemClass, OSType itemCreator, UInt32 length, const void* data, KCItemRef* item)
{
	if (!item || (length && !data))
		return paramErr;
	*item = NULL;
	// Security creates persistent items directly and has no uncommitted item interface.
	return errKCNotAvailable;
}

OSStatus KCSetAttribute(KCItemRef item, KCAttribute* attr)
{
	return item && attr ? errKCNotAvailable : paramErr;
}

OSStatus KCGetAttribute(KCItemRef item, KCAttribute* attr, UInt32* actualLength)
{
	if (!attr)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainItemCopyContent);
	SECURITY_FUNCTION(SecKeychainItemFreeContent);
	if (!SecKeychainItemCopyContent || !SecKeychainItemFreeContent)
		return errKCNotAvailable;
	KCAttribute result = { .tag = attr->tag };
	KCAttributeList list = { 1, &result };
	OSStatus status = SecKeychainItemCopyContent(item, NULL, &list, NULL, NULL);
	if (status == noErr) {
		status = result.length && !result.data ? errKCNoSuchAttr :
			copyValue(attr->data, attr->length, actualLength, result.data, result.length);
		SecKeychainItemFreeContent(&list, NULL);
	}
	return status;
}

OSStatus KCSetData(KCItemRef item, UInt32 length, const void* data)
{
	return item && (!length || data) ? errKCNotAvailable : paramErr;
}

OSStatus KCUpdateItem(KCItemRef item)
{
	return item ? errKCNotAvailable : paramErr;
}

OSStatus KCReleaseItem(KCItemRef* item)
{
	if (!item)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainItemGetTypeID);
	return SecKeychainItemGetTypeID ? releaseReference(item, SecKeychainItemGetTypeID(), errKCInvalidItemRef)
		: errKCNotAvailable;
}

OSStatus KCCopyItem(KCItemRef item, KCRef destKeychain, KCItemRef* copy)
{
	if (!copy)
		return paramErr;
	*copy = NULL;
	SECURITY_FUNCTION(SecKeychainItemCreateCopy);
	return SecKeychainItemCreateCopy ? SecKeychainItemCreateCopy(item, destKeychain, NULL, copy) : errKCNotAvailable;
}

OSStatus KCFindFirstItem(KCRef keychain, const KCAttributeList* attrList, KCSearchRef* search, KCItemRef* item)
{
	if (!search || !item || (attrList && attrList->count && !attrList->attr))
		return paramErr;
	*search = NULL;
	*item = NULL;
	SECURITY_FUNCTION(SecKeychainSearchCreateFromAttributes);
	if (!SecKeychainSearchCreateFromAttributes)
		return errKCNotAvailable;

	SecItemClass itemClass = 0;
	CFAllocatorRef allocator = kCFAllocatorDefault;
	size_t count = attrList ? attrList->count : 0;
	if (count > LONG_MAX / sizeof(KCAttribute))
		return paramErr;
	KCAttribute* attributes = count ? CFAllocatorAllocate(allocator, count * sizeof(*attributes), 0) : NULL;
	if (count && !attributes)
		return memFullErr;

	KCAttributeList filter = { 0, attributes };
	for (size_t i = 0; i < count; ++i) {
		KCAttribute attr = attrList->attr[i];
		if (attr.tag != kClassKCItemAttr)
			attributes[filter.count++] = attr;
		else if (attr.data && attr.length == sizeof(itemClass))
			memcpy(&itemClass, attr.data, sizeof(itemClass));
	}
	OSStatus status = itemClass ? SecKeychainSearchCreateFromAttributes(keychain, itemClass, &filter, search)
		: errKCNoSuchClass;
	if (attributes)
		CFAllocatorDeallocate(allocator, attributes);
	if (status != noErr)
		return status;
	status = KCFindNextItem(*search, item);
	if (status != noErr) {
		CFRelease(*search);
		*search = NULL;
	}
	return status;
}

OSStatus KCFindNextItem(KCSearchRef search, KCItemRef* item)
{
	if (!item)
		return paramErr;
	*item = NULL;
	SECURITY_FUNCTION(SecKeychainSearchCopyNext);
	return SecKeychainSearchCopyNext ? SecKeychainSearchCopyNext(search, item) : errKCNotAvailable;
}

OSStatus KCReleaseSearch(KCSearchRef* search)
{
	if (!search)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainSearchGetTypeID);
	return SecKeychainSearchGetTypeID ? releaseReference(search, SecKeychainSearchGetTypeID(), errKCInvalidSearchRef)
		: errKCNotAvailable;
}

OSStatus KCDeleteItem(KCItemRef item)
{
	if (!item)
		return errKCInvalidItemRef;
	SECURITY_FUNCTION(SecKeychainItemDelete);
	return SecKeychainItemDelete ? SecKeychainItemDelete(item) : errKCNotAvailable;
}

OSStatus KCLock(KCRef keychain)
{
	SECURITY_FUNCTION(SecKeychainLock);
	return SecKeychainLock ? SecKeychainLock(keychain) : errKCNotAvailable;
}

#endif
