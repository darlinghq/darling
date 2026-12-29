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
#include <CoreFoundation/CFRuntime.h>
#include <Security/SecKeychain.h>
#include <Security/SecKeychainItem.h>
#include <Security/SecKeychainSearch.h>
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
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

static OSStatus copyNativeItem(KCItemRef item, SecKeychainItemRef* native);

OSStatus KCGetKeychain(KCItemRef item, KCRef* keychain)
{
	if (!keychain)
		return paramErr;
	*keychain = NULL;
	SECURITY_FUNCTION(SecKeychainItemCopyKeychain);
	SecKeychainItemRef native;
	OSStatus status = copyNativeItem(item, &native);
	if (status == noErr) {
		status = SecKeychainItemCopyKeychain ? SecKeychainItemCopyKeychain(native, keychain) : errKCNotAvailable;
		CFRelease(native);
	}
	return status;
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
	if (actualLength)
		*actualLength = 0;
	if (!data && !actualLength)
		return paramErr;
	SECURITY_FUNCTION(SecKeychainItemCopyContent);
	SECURITY_FUNCTION(SecKeychainItemFreeContent);
	if (!SecKeychainItemCopyContent || !SecKeychainItemFreeContent)
		return errKCNotAvailable;

	// Security authorizes the read before the legacy caller sees any bytes or length.
	UInt32 length = 0;
	void* value = NULL;
	SecKeychainItemRef native;
	OSStatus status = copyNativeItem(item, &native);
	if (status != noErr)
		return status;
	status = SecKeychainItemCopyContent(native, NULL, NULL, &length, &value);
	CFRelease(native);
	if (status == noErr)
		status = length && !value ? errKCDataNotAvailable : copyValue(data, maxLength, actualLength, value, length);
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
	if (actualLength)
		*actualLength = 0;
	if (outItem)
		*outItem = NULL;
	if (!SecKeychainFindGenericPassword)
		return errKCNotAvailable;
	KCItemRef item = NULL;
	OSStatus status = SecKeychainFindGenericPassword(NULL, service.length, service.bytes, account.length, account.bytes,
		NULL, NULL, &item);
	return finishPasswordLookup(status, item, maxLength, data, actualLength, outItem);
}

static OSStatus findInternet(KCString server, KCString domain, KCString account, KCString path, UInt16 port,
	OSType protocol, OSType authType, UInt32 maxLength, void* data, UInt32* actualLength, KCItemRef* outItem)
{
	SECURITY_FUNCTION(SecKeychainFindInternetPassword);
	if (actualLength)
		*actualLength = 0;
	if (outItem)
		*outItem = NULL;
	if (!SecKeychainFindInternetPassword)
		return errKCNotAvailable;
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
	if (actualLength)
		*actualLength = 0;
	if (outItem)
		*outItem = NULL;
	if (!SecKeychainSearchCreateFromAttributes || !SecKeychainSearchCopyNext)
		return errKCNotAvailable;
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

typedef struct Callback {
	struct Callback* next;
	UInt64 serial;
	KCCallbackUPP proc;
	KCEventMask mask;
	void* context;
} Callback;

static pthread_mutex_t callbackLock = PTHREAD_MUTEX_INITIALIZER;
static Callback* callbacks;
static UInt64 callbackSerial;
static Boolean callbackInstalled;
static Boolean callbackInstalling;

enum {
	legacySecurityEvents = kLockKCEventMask | kUnlockKCEventMask | kAddKCEventMask |
		kDeleteKCEventMask | kUpdateKCEventMask | kPasswordChangedKCEventMask |
		kDefaultChangedKCEventMask | kDataAccessKCEventMask | (1 << kKeychainListChangedKCEvent)
};

static OSStatus securityCallback(SecKeychainEvent event, SecKeychainCallbackInfo* info, void* context)
{
	if (event >= 16 || !(legacySecurityEvents & (1U << event)))
		return noErr;

	pthread_mutex_lock(&callbackLock);
	UInt64 ceiling = callbackSerial;
	while (ceiling) {
		Callback* entry = callbacks;
		while (entry && (entry->serial > ceiling || !(entry->mask & (1U << event))))
			entry = entry->next;
		if (!entry)
			break;
		KCCallbackUPP proc = entry->proc;
		void* userContext = entry->context;
		ceiling = entry->serial - 1;
		pthread_mutex_unlock(&callbackLock);

		// Security supplies a Unix PID and no classic event record.
		// GUESS: Use version zero for the classic record.
		KCCallbackInfo legacy = { 0 };
		if (info) {
			legacy.item = info->item;
			legacy.keychain = info->keychain;
		}
		InvokeKCCallbackUPP(event, &legacy, userContext, proc);
		pthread_mutex_lock(&callbackLock);
	}
	pthread_mutex_unlock(&callbackLock);
	return noErr;
}

static Callback** callbackSlot(KCCallbackUPP proc)
{
	Callback** slot = &callbacks;
	while (*slot && (*slot)->proc != proc)
		slot = &(*slot)->next;
	return slot;
}

OSStatus KCAddCallback(KCCallbackUPP callbackProc, KCEventMask eventMask, void* userContext)
{
	if (!callbackProc)
		return paramErr;
	if (!(eventMask & legacySecurityEvents))
		return errKCNotAvailable;
	SECURITY_FUNCTION(SecKeychainAddCallback);
	if (!SecKeychainAddCallback)
		return errKCNotAvailable;

	Callback* entry = malloc(sizeof(*entry));
	if (!entry)
		return memFullErr;
	pthread_mutex_lock(&callbackLock);
	OSStatus status = noErr;
	if (*callbackSlot(callbackProc))
		status = errKCDuplicateCallback;
	else if (callbackInstalling)
		status = errKCNotAvailable;
	else if (!callbackInstalled) {
		callbackInstalling = true;
		pthread_mutex_unlock(&callbackLock);
		status = SecKeychainAddCallback(securityCallback, legacySecurityEvents, NULL);
		pthread_mutex_lock(&callbackLock);
		callbackInstalled = status == noErr;
		callbackInstalling = false;
	}
	if (status == noErr) {
		*entry = (Callback) { callbacks, ++callbackSerial, callbackProc, eventMask, userContext };
		callbacks = entry;
	}
	pthread_mutex_unlock(&callbackLock);
	if (status != noErr)
		free(entry);
	return status;
}

OSStatus KCRemoveCallback(KCCallbackUPP callbackProc)
{
	if (!callbackProc)
		return paramErr;
	pthread_mutex_lock(&callbackLock);
	Callback** slot = callbackSlot(callbackProc);
	Callback* entry = *slot;
	if (entry)
		*slot = entry->next;
	pthread_mutex_unlock(&callbackLock);
	if (!entry)
		return errKCInvalidCallback;
	free(entry);
	return noErr;
}

typedef struct ItemChanges {
	KCAttributeList attributes;
	void* data;
	UInt32 length;
	Boolean committing;
} ItemChanges;

typedef struct LegacyItem {
	CFRuntimeBase base;
	SecKeychainItemRef native;
	KCItemClass itemClass;
	ItemChanges changes;
} LegacyItem;

typedef struct NativeChanges {
	struct NativeChanges* next;
	SecKeychainItemRef item;
	ItemChanges changes;
} NativeChanges;

static pthread_mutex_t itemLock = PTHREAD_MUTEX_INITIALIZER;
static CFTypeID legacyItemType;
static pthread_once_t legacyItemOnce = PTHREAD_ONCE_INIT;
static NativeChanges* pendingChanges;

static void clearChanges(ItemChanges* changes)
{
	for (UInt32 i = 0; i < changes->attributes.count; ++i) {
		KCAttribute* attr = &changes->attributes.attr[i];
		clearSecret(attr->data, attr->length);
		free(attr->data);
	}
	free(changes->attributes.attr);
	clearSecret(changes->data, changes->length);
	free(changes->data);
	*changes = (ItemChanges) { 0 };
}

static void finalizeLegacyItem(CFTypeRef ref)
{
	LegacyItem* item = (LegacyItem*) ref;
	clearChanges(&item->changes);
	if (item->native)
		CFRelease(item->native);
}

static void registerLegacyItem(void)
{
	static const CFRuntimeClass itemClass = {
		.className = "KCItem",
		.finalize = finalizeLegacyItem,
	};
	legacyItemType = _CFRuntimeRegisterClass(&itemClass);
}

static LegacyItem* legacyItem(KCItemRef item)
{
	return item && CFGetTypeID(item) == legacyItemType ? (LegacyItem*) item : NULL;
}

static OSStatus validateItem(KCItemRef item, LegacyItem** legacy)
{
	*legacy = NULL;
	if (!item)
		return errKCInvalidItemRef;
	pthread_once(&legacyItemOnce, registerLegacyItem);
	*legacy = legacyItem(item);
	if (*legacy)
		return noErr;
	SECURITY_FUNCTION(SecKeychainItemGetTypeID);
	if (!SecKeychainItemGetTypeID)
		return errKCNotAvailable;
	return CFGetTypeID(item) == SecKeychainItemGetTypeID() ? noErr : errKCInvalidItemRef;
}

static OSStatus copyNativeItem(KCItemRef item, SecKeychainItemRef* native)
{
	LegacyItem* legacy;
	OSStatus status = validateItem(item, &legacy);
	if (status != noErr)
		return status;
	pthread_mutex_lock(&itemLock);
	*native = legacy ? legacy->native : item;
	if (*native)
		CFRetain(*native);
	pthread_mutex_unlock(&itemLock);
	return *native ? noErr : errKCDataNotAvailable;
}

static NativeChanges** nativeChangesSlot(KCItemRef item)
{
	NativeChanges** slot = &pendingChanges;
	while (*slot && (*slot)->item != item)
		slot = &(*slot)->next;
	return slot;
}

static ItemChanges* changesForItem(KCItemRef item, LegacyItem* legacy)
{
	if (legacy)
		return &legacy->changes;
	NativeChanges** slot = nativeChangesSlot(item);
	if (!*slot) {
		*slot = calloc(1, sizeof(**slot));
		if (*slot)
			(*slot)->item = (SecKeychainItemRef) CFRetain(item);
	}
	return *slot ? &(*slot)->changes : NULL;
}

static void discardNativeChanges(KCItemRef ref)
{
	pthread_mutex_lock(&itemLock);
	NativeChanges** slot = nativeChangesSlot(ref);
	NativeChanges* entry = *slot;
	if (entry && !entry->changes.committing)
		*slot = entry->next;
	else
		entry = NULL;
	pthread_mutex_unlock(&itemLock);
	if (entry) {
		clearChanges(&entry->changes);
		CFRelease(entry->item);
		free(entry);
	}
}

OSStatus KCNewItem(KCItemClass itemClass, OSType itemCreator, UInt32 length, const void* data, KCItemRef* item)
{
	if (!item)
		return paramErr;
	*item = NULL;
	if (length && !data)
		return paramErr;
	if (itemClass != kGenericPasswordKCItemClass && itemClass != kInternetPasswordKCItemClass &&
		itemClass != kAppleSharePasswordKCItemClass && itemClass != kCertificateKCItemClass)
		return errKCNoSuchClass;
	pthread_once(&legacyItemOnce, registerLegacyItem);
	LegacyItem* ref = (LegacyItem*) _CFRuntimeCreateInstance(NULL, legacyItemType,
		sizeof(*ref) - sizeof(CFRuntimeBase), NULL);
	if (!ref)
		return memFullErr;
	ref->native = NULL;
	ref->itemClass = itemClass;
	ref->changes = (ItemChanges) { 0 };
	KCItemRef value = (KCItemRef) ref;
	OSStatus status = KCSetData(value, length, data);
	if (status == noErr && itemCreator) {
		KCAttribute creator = { kCreatorKCItemAttr, sizeof(itemCreator), &itemCreator };
		status = KCSetAttribute(value, &creator);
	}
	if (status == noErr)
		*item = value;
	else
		CFRelease(value);
	return status;
}

static KCAttribute* findAttribute(KCAttributeList* list, KCAttrType tag)
{
	for (UInt32 i = 0; i < list->count; ++i)
		if (list->attr[i].tag == tag)
			return &list->attr[i];
	return NULL;
}

static OSStatus stageAttribute(ItemChanges* changes, const KCAttribute* attr)
{
	if (!changes)
		return memFullErr;
	if (changes->committing)
		return errKCReadOnly;
	void* data = malloc(attr->length ? attr->length : 1);
	if (!data)
		return memFullErr;
	if (attr->length)
		memcpy(data, attr->data, attr->length);
	KCAttributeList* list = &changes->attributes;
	KCAttribute* entry = findAttribute(list, attr->tag);
	if (!entry) {
		if (list->count >= SIZE_MAX / sizeof(*entry)) {
			clearSecret(data, attr->length);
			free(data);
			return errKCDataTooLarge;
		}
		KCAttribute* attributes = realloc(list->attr, (list->count + 1) * sizeof(*entry));
		if (!attributes) {
			clearSecret(data, attr->length);
			free(data);
			return memFullErr;
		}
		list->attr = attributes;
		entry = &attributes[list->count++];
	} else {
		clearSecret(entry->data, entry->length);
		free(entry->data);
	}
	*entry = (KCAttribute) { attr->tag, attr->length, data };
	return noErr;
}

OSStatus KCSetAttribute(KCItemRef item, KCAttribute* attr)
{
	if (!item || !attr || (attr->length && !attr->data))
		return paramErr;
	LegacyItem* legacy;
	OSStatus status = validateItem(item, &legacy);
	if (status != noErr)
		return status;
	if (attr->tag == kClassKCItemAttr)
		return errKCReadOnlyAttr;
	if ((attr->tag == kCreatorKCItemAttr || attr->tag == kTypeKCItemAttr) && attr->length != sizeof(OSType))
		return paramErr;
	pthread_mutex_lock(&itemLock);
	status = stageAttribute(changesForItem(item, legacy), attr);
	pthread_mutex_unlock(&itemLock);
	return status;
}

OSStatus KCGetAttribute(KCItemRef item, KCAttribute* attr, UInt32* actualLength)
{
	if (actualLength)
		*actualLength = 0;
	if (!attr)
		return paramErr;
	LegacyItem* legacy;
	OSStatus status = validateItem(item, &legacy);
	if (status != noErr)
		return status;

	pthread_mutex_lock(&itemLock);
	NativeChanges* nativeChanges = legacy ? NULL : *nativeChangesSlot(item);
	ItemChanges* changes = legacy ? &legacy->changes : nativeChanges ? &nativeChanges->changes : NULL;
	KCAttribute* pending = changes ? findAttribute(&changes->attributes, attr->tag) : NULL;
	if (legacy && attr->tag == kClassKCItemAttr)
		status = copyValue(attr->data, attr->length, actualLength, &legacy->itemClass, sizeof(legacy->itemClass));
	else if (pending)
		status = copyValue(attr->data, attr->length, actualLength, pending->data, pending->length);
	else
		status = errKCNoSuchAttr;
	Boolean useNative = !pending && (!legacy || (legacy->native && attr->tag != kClassKCItemAttr));
	pthread_mutex_unlock(&itemLock);
	if (!useNative)
		return status;

	SECURITY_FUNCTION(SecKeychainItemCopyContent);
	SECURITY_FUNCTION(SecKeychainItemFreeContent);
	if (!SecKeychainItemCopyContent || !SecKeychainItemFreeContent)
		return errKCNotAvailable;
	SecKeychainItemRef native;
	status = copyNativeItem(item, &native);
	if (status != noErr)
		return status;
	KCAttribute result = { .tag = attr->tag };
	KCAttributeList list = { 1, &result };
	SecItemClass itemClass;
	Boolean classQuery = attr->tag == kClassKCItemAttr;
	status = SecKeychainItemCopyContent(native, classQuery ? &itemClass : NULL, classQuery ? NULL : &list, NULL, NULL);
	CFRelease(native);
	if (status == noErr && classQuery)
		return copyValue(attr->data, attr->length, actualLength, &itemClass, sizeof(itemClass));
	if (status == noErr) {
		status = result.length && !result.data ? errKCNoSuchAttr :
			copyValue(attr->data, attr->length, actualLength, result.data, result.length);
		SecKeychainItemFreeContent(&list, NULL);
	}
	return status;
}

OSStatus KCSetData(KCItemRef item, UInt32 length, const void* data)
{
	if (!item || (length && !data))
		return paramErr;
	LegacyItem* legacy;
	OSStatus status = validateItem(item, &legacy);
	if (status != noErr)
		return status;
	void* copy = malloc(length ? length : 1);
	if (!copy)
		return memFullErr;
	if (length)
		memcpy(copy, data, length);
	pthread_mutex_lock(&itemLock);
	ItemChanges* changes = changesForItem(item, legacy);
	if (!changes)
		status = memFullErr;
	else if (changes->committing)
		status = errKCReadOnly;
	else {
		void* old = changes->data;
		UInt32 oldLength = changes->length;
		changes->data = copy;
		changes->length = length;
		copy = old;
		length = oldLength;
	}
	pthread_mutex_unlock(&itemLock);
	clearSecret(copy, copy ? length : 0);
	free(copy);
	return status;
}

static OSStatus writeItem(KCItemRef item, Boolean addNew)
{
	if (!item)
		return paramErr;
	LegacyItem* legacy;
	OSStatus status = validateItem(item, &legacy);
	if (status != noErr)
		return status;
	SECURITY_FUNCTION(SecKeychainItemCreateFromContent);
	SECURITY_FUNCTION(SecKeychainItemModifyContent);
	SECURITY_FUNCTION(SecKeychainItemModifyAttributesAndData);

	CFRetain(item);
	pthread_mutex_lock(&itemLock);
	NativeChanges* pending = legacy ? NULL : *nativeChangesSlot(item);
	ItemChanges* changes = legacy ? &legacy->changes : pending ? &pending->changes : NULL;
	if (!changes || changes->committing) {
		// A persisted item with no staged edits has nothing to write.
		OSStatus result = changes ? errKCReadOnly : noErr;
		pthread_mutex_unlock(&itemLock);
		CFRelease(item);
		return result;
	}
	changes->committing = true;
	SecKeychainItemRef native = legacy ? legacy->native : item;
	// Only KCAddItem() puts a new item into a keychain. GUESS: the error of an update before that.
	if (!native && !addNew) {
		changes->committing = false;
		pthread_mutex_unlock(&itemLock);
		CFRelease(item);
		return errKCInvalidItemRef;
	}
	pthread_mutex_unlock(&itemLock);

	// Security can dispatch notifications while persisting the changes.
	SecKeychainItemRef created = NULL;
	if (!native) {
		status = SecKeychainItemCreateFromContent ?
			SecKeychainItemCreateFromContent(legacy->itemClass, &changes->attributes,
				changes->length, changes->data, NULL, NULL, &created) : errKCNotAvailable;
		if (status == noErr && !created)
			status = errKCNotAvailable;
	} else if (changes->attributes.count || changes->data) {
		KCAttributeList* attributes = changes->attributes.count ? &changes->attributes : NULL;
		if (SecKeychainItemModifyContent)
			status = SecKeychainItemModifyContent(native, attributes, changes->length, changes->data);
		else if (SecKeychainItemModifyAttributesAndData)
			status = SecKeychainItemModifyAttributesAndData(native, attributes, changes->length, changes->data);
		else
			status = errKCNotAvailable;
	}
	pthread_mutex_lock(&itemLock);
	if (status == noErr) {
		if (created)
			legacy->native = created;
		clearChanges(changes);
		if (pending)
			*nativeChangesSlot(item) = pending->next;
	} else
		changes->committing = false;
	pthread_mutex_unlock(&itemLock);
	if (status == noErr && pending) {
		CFRelease(pending->item);
		free(pending);
	}
	CFRelease(item);
	return status;
}

OSStatus KCUpdateItem(KCItemRef item)
{
	return writeItem(item, false);
}

// Private to KCAddItem() in SecurityHI: the staged values of a new item are kept here.
OSStatus _KCAddNewItem(KCItemRef item)
{
	return writeItem(item, true);
}

OSStatus KCReleaseItem(KCItemRef* item)
{
	if (!item)
		return paramErr;
	LegacyItem* legacy;
	OSStatus status = validateItem(*item, &legacy);
	if (status != noErr)
		return status;
	KCItemRef ref = *item;
	*item = NULL;
	if (!legacy)
		discardNativeChanges(ref);
	CFRelease(ref);
	return noErr;
}

OSStatus KCCopyItem(KCItemRef item, KCRef destKeychain, KCItemRef* copy)
{
	if (!copy)
		return paramErr;
	*copy = NULL;
	SECURITY_FUNCTION(SecKeychainItemCreateCopy);
	if (!SecKeychainItemCreateCopy)
		return errKCNotAvailable;
	SecKeychainItemRef native;
	OSStatus status = copyNativeItem(item, &native);
	if (status == noErr) {
		status = SecKeychainItemCreateCopy(native, destKeychain, NULL, copy);
		CFRelease(native);
	}
	return status;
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
	if (!SecKeychainItemDelete)
		return errKCNotAvailable;
	SecKeychainItemRef native;
	OSStatus status = copyNativeItem(item, &native);
	if (status == noErr) {
		status = SecKeychainItemDelete(native);
		if (status == noErr)
			discardNativeChanges(native);
		CFRelease(native);
	}
	return status;
}

OSStatus KCLock(KCRef keychain)
{
	SECURITY_FUNCTION(SecKeychainLock);
	return SecKeychainLock ? SecKeychainLock(keychain) : errKCNotAvailable;
}

#endif
