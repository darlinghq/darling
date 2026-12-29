/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef _OSSERVICES_KEYCHAINCORE_H
#define _OSSERVICES_KEYCHAINCORE_H

#ifndef DARLING
#include <Security/Security.h>
#endif

#if !__LP64__

#include <CarbonCore/Aliases.h>
#include <CarbonCore/Files.h>
#include <Security/SecBase.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef SecKeychainRef KCRef;
typedef SecKeychainItemRef KCItemRef;
typedef SecKeychainSearchRef KCSearchRef;
typedef SecKeychainAttrType KCAttrType;
typedef SecKeychainStatus KCStatus;
typedef SecKeychainAttribute KCAttribute;
typedef SecKeychainAttributeList KCAttributeList;
typedef FourCharCode KCItemClass;
typedef FourCharCode KCItemAttr;
typedef FourCharCode KCAuthType;
typedef FourCharCode KCProtocolType;
typedef UInt16 KCEvent;
typedef UInt16 KCEventMask;
typedef UInt8 AFPServerSignature[16];

enum {
	kIdleKCEvent = 0,
	kLockKCEvent = 1,
	kUnlockKCEvent = 2,
	kAddKCEvent = 3,
	kDeleteKCEvent = 4,
	kUpdateKCEvent = 5,
	kPasswordChangedKCEvent = 6,
	kSystemKCEvent = 8,
	kDefaultChangedKCEvent = 9,
	kDataAccessKCEvent = 10,
	kKeychainListChangedKCEvent = 11,
};

enum {
	kIdleKCEventMask = 1 << kIdleKCEvent,
	kLockKCEventMask = 1 << kLockKCEvent,
	kUnlockKCEventMask = 1 << kUnlockKCEvent,
	kAddKCEventMask = 1 << kAddKCEvent,
	kDeleteKCEventMask = 1 << kDeleteKCEvent,
	kUpdateKCEventMask = 1 << kUpdateKCEvent,
	kPasswordChangedKCEventMask = 1 << kPasswordChangedKCEvent,
	kSystemEventKCEventMask = 1 << kSystemKCEvent,
	kDefaultChangedKCEventMask = 1 << kDefaultChangedKCEvent,
	kDataAccessKCEventMask = 1 << kDataAccessKCEvent,
	kEveryKCEventMask = 0xffff,
};

enum {
	kUnlockStateKCStatus = 1,
	kRdPermKCStatus = 2,
	kWrPermKCStatus = 4,
	kCertificateKCItemClass = 'cert',
	kAppleSharePasswordKCItemClass = 'ashp',
	kInternetPasswordKCItemClass = 'inet',
	kGenericPasswordKCItemClass = 'genp',
	kAnyPort = 0,
	kAnyProtocol = 0,
	kAnyAuthType = 0,
};

enum {
	kClassKCItemAttr = 'clas',
	kCreationDateKCItemAttr = 'cdat',
	kModDateKCItemAttr = 'mdat',
	kDescriptionKCItemAttr = 'desc',
	kCommentKCItemAttr = 'icmt',
	kCreatorKCItemAttr = 'crtr',
	kTypeKCItemAttr = 'type',
	kScriptCodeKCItemAttr = 'scrp',
	kLabelKCItemAttr = 'labl',
	kInvisibleKCItemAttr = 'invi',
	kNegativeKCItemAttr = 'nega',
	kCustomIconKCItemAttr = 'cusi',
	kAccountKCItemAttr = 'acct',
	kServiceKCItemAttr = 'svce',
	kGenericKCItemAttr = 'gena',
	kSecurityDomainKCItemAttr = 'sdmn',
	kServerKCItemAttr = 'srvr',
	kAuthTypeKCItemAttr = 'atyp',
	kPortKCItemAttr = 'port',
	kPathKCItemAttr = 'path',
	kVolumeKCItemAttr = 'vlme',
	kAddressKCItemAttr = 'addr',
	kSignatureKCItemAttr = 'ssig',
	kProtocolKCItemAttr = 'ptcl',
	kSubjectKCItemAttr = 'subj',
	kCommonNameKCItemAttr = 0x00636e20,
	kIssuerKCItemAttr = 'issu',
	kSerialNumberKCItemAttr = 'snbr',
	kEMailKCItemAttr = 'mail',
	kPublicKeyHashKCItemAttr = 'hpky',
	kIssuerURLKCItemAttr = 'iurl',
	kEncryptKCItemAttr = 'encr',
	kDecryptKCItemAttr = 'decr',
	kSignKCItemAttr = 'sign',
	kVerifyKCItemAttr = 'veri',
	kWrapKCItemAttr = 'wrap',
	kUnwrapKCItemAttr = 'unwr',
	kStartDateKCItemAttr = 'sdat',
	kEndDateKCItemAttr = 'edat'
};

#pragma options align=mac68k
typedef struct KCCallbackInfo {
	UInt32 version;
	KCItemRef item;
	long processID[2];
	long event[4];
	KCRef keychain;
} KCCallbackInfo;
#pragma options align=reset

typedef OSStatus (*KCCallbackProcPtr)(KCEvent keychainEvent, KCCallbackInfo *info, void *userContext);
typedef KCCallbackProcPtr KCCallbackUPP;

OSStatus KCSetInteractionAllowed(Boolean state);
Boolean KCIsInteractionAllowed(void);
OSStatus KCMakeKCRefFromFSSpec(FSSpec*keychainFSSpec, KCRef*keychain);
OSStatus KCMakeKCRefFromAlias(AliasHandle keychainAlias, KCRef*keychain);
OSStatus KCMakeAliasFromKCRef(KCRef keychain, AliasHandle*keychainAlias);
OSStatus KCReleaseKeychain(KCRef*keychain);
OSStatus KCGetDefaultKeychain(KCRef*keychain);
OSStatus KCSetDefaultKeychain(KCRef keychain);
OSStatus KCGetStatus(KCRef keychain, UInt32*keychainStatus);
OSStatus KCGetKeychain(KCItemRef item, KCRef*keychain);
OSStatus KCGetKeychainName(KCRef keychain, StringPtr keychainName);
UInt16 KCCountKeychains(void);
OSStatus KCGetIndKeychain(UInt16 index, KCRef*keychain);
KCCallbackUPP NewKCCallbackUPP(KCCallbackProcPtr userRoutine);
void DisposeKCCallbackUPP(KCCallbackUPP userUPP);
OSStatus InvokeKCCallbackUPP(KCEvent keychainEvent, KCCallbackInfo*info, void*userContext,
	KCCallbackUPP userUPP);
OSStatus KCFindAppleSharePassword(AFPServerSignature*serverSignature, ConstStringPtr serverAddress,
	ConstStringPtr serverName, ConstStringPtr volumeName, ConstStringPtr accountName, UInt32 maxLength,
	void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus KCFindInternetPassword(ConstStringPtr serverName, ConstStringPtr securityDomain,
	ConstStringPtr accountName, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus KCFindInternetPasswordWithPath(ConstStringPtr serverName, ConstStringPtr securityDomain,
	ConstStringPtr accountName, ConstStringPtr path, UInt16 port, OSType protocol, OSType authType,
	UInt32 maxLength, void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus KCFindGenericPassword(ConstStringPtr serviceName, ConstStringPtr accountName, UInt32
	maxLength, void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus KCAddCallback(KCCallbackUPP callbackProc, KCEventMask eventMask, void*userContext);
OSStatus KCRemoveCallback(KCCallbackUPP callbackProc);
OSStatus KCNewItem(KCItemClass itemClass, OSType itemCreator, UInt32 length, const void*data,
	KCItemRef*item);
OSStatus KCSetAttribute(KCItemRef item, KCAttribute*attr);
OSStatus KCGetAttribute(KCItemRef item, KCAttribute*attr, UInt32*actualLength);
OSStatus KCSetData(KCItemRef item, UInt32 length, const void*data);
OSStatus KCUpdateItem(KCItemRef item);
OSStatus KCReleaseItem(KCItemRef*item);
OSStatus KCCopyItem(KCItemRef item, KCRef destKeychain, KCItemRef*copy);
OSStatus KCFindFirstItem(KCRef keychain, const KCAttributeList*attrList, KCSearchRef*search,
	KCItemRef*item);
OSStatus KCFindNextItem(KCSearchRef search, KCItemRef*item);
OSStatus KCReleaseSearch(KCSearchRef*search);
OSStatus KCDeleteItem(KCItemRef item);
OSStatus KCGetData(KCItemRef item, UInt32 maxLength, void*data, UInt32*actualLength);
OSStatus KCLock(KCRef keychain);
OSStatus kcgetkeychainname(KCRef keychain, char*keychainName);
OSStatus kcfindapplesharepassword(AFPServerSignature*serverSignature, const char*serverAddress,
	const char*serverName, const char*volumeName, const char*accountName, UInt32 maxLength,
	void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus kcfindinternetpassword(const char*serverName, const char*securityDomain, const
	char*accountName, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus kcfindinternetpasswordwithpath(const char*serverName, const char*securityDomain, const
	char*accountName, const char*path, UInt16 port, OSType protocol, OSType authType, UInt32 maxLength,
	void*passwordData, UInt32*actualLength, KCItemRef*item);
OSStatus kcfindgenericpassword(const char*serviceName, const char*accountName, UInt32 maxLength,
	void*passwordData, UInt32*actualLength, KCItemRef*item);

#ifdef __cplusplus
}
#endif

#endif
#endif
