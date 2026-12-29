/* SPDX-License-Identifier: GPL-3.0-only */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#define DEFAULT_FRAMEWORK_PATH "/System/Library/PrivateFrameworks/EAP8021X.framework/EAP8021X"

typedef void (*void_fn)(void);
typedef int (*int_fn)(void);
typedef void *(*ptr_fn)(void);

static const char *const kAllSymbols[] = {
	"eapaka_introspect", "eapfast_introspect", "eapgtc_introspect", "eapmschapv2_introspect",
	"eapsim_introspect", "eaptls_introspect", "eapttls_introspect", "leap_introspect", "md5_introspect",
	"peap_introspect", "AKAAuthResultsInit", "AKAAuthResultsRelease", "AKAAuthResultsSetAUTS",
	"AKAAuthResultsSetCK", "AKAAuthResultsSetIK", "AKAAuthResultsSetRES", "EAPBoringSSLSessionComputeKeyData",
	"EAPBoringSSLSessionContextCreate", "EAPBoringSSLSessionContextFree",
	"EAPBoringSSLSessionCopyServerCertificates", "EAPBoringSSLSessionGetCurrentState",
	"EAPBoringSSLSessionGetCurrentStateDescription", "EAPBoringSSLSessionGetNegotiatedTLSVersion",
	"EAPBoringSSLSessionGetSecTrust", "EAPBoringSSLSessionGetSessionResumed", "EAPBoringSSLSessionHandshake",
	"EAPBoringSSLSessionStart", "EAPBoringSSLSessionStop", "EAPBoringSSLUtilGetPreferredTLSVersions",
	"EAPCFDataArrayCreateSecCertificateArray", "EAPClientConfigurationCopyAndImport",
	"EAPClientConfigurationCopyShareable", "EAPClientModuleAddBuiltinModule", "EAPClientModuleDefaultType",
	"EAPClientModuleLookup", "EAPClientModulePluginCopyIdentity", "EAPClientModulePluginCopyPacketDescription",
	"EAPClientModulePluginEAPName", "EAPClientModulePluginEAPType", "EAPClientModulePluginFailureString",
	"EAPClientModulePluginFree", "EAPClientModulePluginFreePacket", "EAPClientModulePluginInit",
	"EAPClientModulePluginIntrospect", "EAPClientModulePluginMasterSessionKeyCopyBytes",
	"EAPClientModulePluginPacketDump", "EAPClientModulePluginProcess", "EAPClientModulePluginPublishProperties",
	"EAPClientModulePluginRequireProperties", "EAPClientModulePluginServerKey",
	"EAPClientModulePluginSessionKey", "EAPClientModulePluginUserName", "EAPCodeStr", "EAPCodeValid",
	"EAPLogGetLogHandle", "EAPLogInit", "eapol_socket", "EAPOLClientActivate", "EAPOLClientAttach",
	"EAPOLClientCancel", "EAPOLClientDetach", "EAPOLClientEstablishSession", "EAPOLClientForceRenew",
	"EAPOLClientGetConfig", "EAPOLClientReportStatus", "EAPOLClientSetACLForIdentity",
	"EAPOLClientUserCancelled", "EAPOLClientConfigurationAddProfile",
	"EAPOLClientConfigurationCopyAllLoginWindowProfiles", "EAPOLClientConfigurationCopyAllSystemProfiles",
	"EAPOLClientConfigurationCopyLoginWindowProfiles", "EAPOLClientConfigurationCopyMatchingProfiles",
	"EAPOLClientConfigurationCopyProfiles", "EAPOLClientConfigurationCreate",
	"EAPOLClientConfigurationCreateWithAuthorization",
	"EAPOLClientConfigurationGetDefaultAuthenticationProperties", "EAPOLClientConfigurationGetProfileWithID",
	"EAPOLClientConfigurationGetProfileWithWLANDomain", "EAPOLClientConfigurationGetProfileWithWLANSSID",
	"EAPOLClientConfigurationGetSystemEthernetProfile", "EAPOLClientConfigurationGetSystemProfile",
	"EAPOLClientConfigurationGetTypeID", "EAPOLClientConfigurationRemoveProfile", "EAPOLClientConfigurationSave",
	"EAPOLClientConfigurationSetDefaultAuthenticationProperties",
	"EAPOLClientConfigurationSetLoginWindowProfiles", "EAPOLClientConfigurationSetSystemEthernetProfile",
	"EAPOLClientConfigurationSetSystemProfile", "EAPOLClientItemIDCopyDictionary",
	"EAPOLClientItemIDCopyIdentity", "EAPOLClientItemIDCopyPasswordItem", "EAPOLClientItemIDCreateDefault",
	"EAPOLClientItemIDCreateWithDictionary", "EAPOLClientItemIDCreateWithProfile",
	"EAPOLClientItemIDCreateWithProfileID", "EAPOLClientItemIDCreateWithWLANDomain",
	"EAPOLClientItemIDCreateWithWLANSSID", "EAPOLClientItemIDGetProfile", "EAPOLClientItemIDGetProfileID",
	"EAPOLClientItemIDGetTypeID", "EAPOLClientItemIDGetWLANSSID", "EAPOLClientItemIDRemovePasswordItem",
	"EAPOLClientItemIDSetIdentity", "EAPOLClientItemIDSetPasswordItem", "EAPOLClientProfileCreate",
	"EAPOLClientProfileCreatePropertyList", "EAPOLClientProfileCreateWithPropertyList",
	"EAPOLClientProfileGetAuthenticationProperties", "EAPOLClientProfileGetID",
	"EAPOLClientProfileGetInformation", "EAPOLClientProfileGetTypeID", "EAPOLClientProfileGetUserDefinedName",
	"EAPOLClientProfileGetWLANDomain", "EAPOLClientProfileGetWLANSSIDAndSecurityType",
	"EAPOLClientProfileSetAuthenticationProperties", "EAPOLClientProfileSetInformation",
	"EAPOLClientProfileSetUserDefinedName", "EAPOLClientProfileSetWLANDomain",
	"EAPOLClientProfileSetWLANSSIDAndSecurityType", "EAPOLControlAnyInterfaceKeyCreate",
	"EAPOLControlCopyAutoDetectInformation", "EAPOLControlCopyItemIDForAuthenticator",
	"EAPOLControlCopyLoginWindowClientItemID", "EAPOLControlCopyLoginWindowConfiguration",
	"EAPOLControlCopyStateAndStatus", "EAPOLControlDidUserCancel", "EAPOLControlIsUserAutoConnectEnabled",
	"EAPOLControlKeyCopyInterface", "EAPOLControlKeyCreate", "EAPOLControlProvideUserInput", "EAPOLControlRetry",
	"EAPOLControlSetItemIDForAuthenticator", "EAPOLControlSetLogLevel", "EAPOLControlSetUserAutoConnectEnabled",
	"EAPOLControlStart", "EAPOLControlStartSystem", "EAPOLControlStartSystemWithClientItemID",
	"EAPOLControlStartWithClientItemID", "EAPOLControlStartWithOptions", "EAPOLControlStop",
	"EAPOLControlUpdate", "EAPOLControlPrefsGetLogFlags", "EAPOLControlPrefsGetRevocationCheck",
	"EAPOLControlPrefsGetUseBoringSSL", "EAPOLControlPrefsInit", "EAPOLControlPrefsSetLogFlags",
	"EAPOLControlPrefsSetRevocationCheck", "EAPOLControlPrefsSetUseBoringSSL", "EAPOLControlPrefsSynchronize",
	"EAPOLIEEE80211KeyDescriptorGetInformation", "EAPOLIEEE80211KeyDescriptorGetKeyDataLength",
	"EAPOLIEEE80211KeyDescriptorGetLength", "EAPOLKeyDescriptorGetLength", "EAPOLKeyDescriptorSetLength",
	"EAPOLPacketGetLength", "EAPOLPacketIsValid", "EAPOLPacketSetLength", "EAPOLPacketTypeStr",
	"EAPOLPacketValid", "EAPOLRC4KeyDescriptorGetLength", "EAPOLRC4KeyDescriptorSetLength",
	"EAPOLSIMGenerationGet", "EAPOLSIMGenerationIncrement", "EAPPacketCreate", "EAPPacketGetLength",
	"EAPPacketIsValid", "EAPPacketSetLength", "EAPPacketValid", "EAPSecCertificateArrayCreateCFDataArray",
	"EAPSecCertificateCopyAttributesDictionary", "EAPSecCertificateCopySHA1DigestString",
	"EAPSecCertificateCopyUserNameString", "EAPSecIdentityCompareIdentityHandle",
	"EAPSecIdentityCreateTrustChain", "EAPSecIdentityHandleCreate", "EAPSecIdentityHandleCreateSecIdentity",
	"EAPSecIdentityHandleCreateSecIdentityTrustChain", "EAPSecIdentityListCreate",
	"EAPSecKeychainPasswordItemCopy", "EAPSecKeychainPasswordItemCopy2", "EAPSecKeychainPasswordItemCreate",
	"EAPSecKeychainPasswordItemCreateUnique", "EAPSecKeychainPasswordItemCreateUniqueWithAccess",
	"EAPSecKeychainPasswordItemCreateWithAccess", "EAPSecKeychainPasswordItemRemove",
	"EAPSecKeychainPasswordItemSet", "EAPSecKeychainPasswordItemSet2", "EAPSecPolicyCopy",
	"EAPSecurityErrorString", "EAPSSLCopyPeerCertificates", "EAPSSLErrorString", "EAPSSLMemoryIORead",
	"EAPSSLMemoryIOWrite", "EAPTLSComputeKeyData", "EAPTLSCopyIdentityTrustChain",
	"EAPTLSCopyTrustExceptionBindings", "EAPTLSLengthIncludedPacketGetMessageLength",
	"EAPTLSLengthIncludedPacketSetMessageLength", "EAPTLSMemIOContextCreate", "EAPTLSPacketCopyDescription",
	"EAPTLSPacketCreate", "EAPTLSPacketCreate2", "EAPTLSRemoveTrustExceptionsBindings",
	"EAPTLSSecTrustApplyExceptionsBinding", "EAPTLSSecTrustEvaluate", "EAPTLSSecTrustSaveExceptionsBinding",
	"EAPTLSSetTrustExceptionBindings", "EAPTLSTrustExceptionsCopy", "EAPTLSVerifyServerCertificateChain",
	"EAPTLSSessionClose", "EAPTLSSessionComputeSessionKey", "EAPTLSSessionCopyPeerCertificates",
	"EAPTLSSessionCreateContext", "EAPTLSSessionFreeContext", "EAPTLSSessionGetNegotiatedCipher",
	"EAPTLSSessionGetNegotiatedTLSProtocolVersion", "EAPTLSSessionGetSecTrust", "EAPTLSSessionGetSessionResumed",
	"EAPTLSSessionGetState", "EAPTLSSessionHandshake", "EAPTLSSessionIsRevocationStatusCheckRequired",
	"EAPTLSSessionSetPeerID", "EAPTypeStr", "isA_SecCertificate", "isA_SecIdentity",
	"kEAPOLAutoDetectAuthenticatorMACAddress", "kEAPOLAutoDetectSecondsSinceLastPacket",
	"kEAPOLClientConfigurationChangedNotifyKey", "kEAPOLClientProfileWLANSecurityTypeAny",
	"kEAPOLClientProfileWLANSecurityTypeWEP", "kEAPOLClientProfileWLANSecurityTypeWPA",
	"kEAPOLClientProfileWLANSecurityTypeWPA2", "kEAPOLControlAutoDetectInformationNotifyKey",
	"kEAPOLControlStartOptionAuthenticationInfo", "kEAPOLControlStartOptionManagerName",
	"kEAPOLControlUserSettingsNotifyKey", "kEAPSecKeychainPropAccount", "kEAPSecKeychainPropAllowRootAccess",
	"kEAPSecKeychainPropDescription", "kEAPSecKeychainPropLabel", "kEAPSecKeychainPropPassword",
	"kEAPSecKeychainPropTrustedApplications", "LinkAddresses_count", "LinkAddresses_create",
	"LinkAddresses_element", "LinkAddresses_free", "LinkAddresses_lookup", "memoryBufferAddData",
	"memoryBufferAllocate", "memoryBufferClear", "memoryBufferInit", "memoryBufferIsComplete",
	"memoryIOClearBuffers", "memoryIOInit", "memoryIOSetDebug", "my_CFDataCreateWithString",
	"my_CFDictionaryGetBooleanValue", "my_CFEqual", "my_CFPropertyListCopyAsXMLString",
	"my_CFPropertyListCreateFromFile", "my_CFPropertyListCreateVMData",
	"my_CFPropertyListCreateWithBytePtrAndLength", "my_CFPropertyListWriteFile", "my_CFRelease",
	"my_CFStringCopyComponent", "my_CFStringCreateWithCString", "my_CFStringCreateWithData",
	"my_CFStringToCString", "my_CFUUIDStringCreate", "my_FieldSetRetainedCFType", "SIMAuthenticateAKA",
	"SIMAuthenticateGSM", "SIMCopyEncryptedIMSIInfo", "SIMCopyIMSI", "SIMCopyOOBPseudonym", "SIMCopyRealm",
	"SIMIsOOBPseudonymSupported", "SIMReportDecryptionError", "MSChap", "MSChap2", "MSChap2AuthResponseValid",
	"MSChap2_MPPEGetAsymetricStartKey", "MSChap2_MPPEGetMasterKey", "MSChapFillWithRandom", "MSChap_MPPE",
	"NTPasswordBlockEncryptNewPasswordWithOldHash", "NTPasswordHashEncryptOldWithNew", "NTSessionKey16",
	"chap_md5", "fprint_bytes", "fprint_data", "print_bytes", "print_bytes_cfstr", "print_data",
	"print_data_cfstr", "sockaddr_dl_print",
};

static const char *const kDataSymbols[] = {
	"kEAPOLAutoDetectAuthenticatorMACAddress", "kEAPOLAutoDetectSecondsSinceLastPacket",
	"kEAPOLClientConfigurationChangedNotifyKey", "kEAPOLClientProfileWLANSecurityTypeAny",
	"kEAPOLClientProfileWLANSecurityTypeWEP", "kEAPOLClientProfileWLANSecurityTypeWPA",
	"kEAPOLClientProfileWLANSecurityTypeWPA2", "kEAPOLControlAutoDetectInformationNotifyKey",
	"kEAPOLControlStartOptionAuthenticationInfo", "kEAPOLControlStartOptionManagerName",
	"kEAPOLControlUserSettingsNotifyKey", "kEAPSecKeychainPropAccount", "kEAPSecKeychainPropAllowRootAccess",
	"kEAPSecKeychainPropDescription", "kEAPSecKeychainPropLabel", "kEAPSecKeychainPropPassword",
	"kEAPSecKeychainPropTrustedApplications",
};

static const char *const kSafeZeroSymbols[] = {
	"EAPCodeValid", "EAPOLPacketIsValid", "EAPOLPacketValid", "EAPPacketIsValid", "EAPPacketValid",
	"EAPOLClientUserCancelled", "EAPOLControlDidUserCancel", "EAPOLControlIsUserAutoConnectEnabled",
	"EAPOLClientConfigurationGetTypeID", "EAPOLClientItemIDGetTypeID", "EAPOLClientProfileGetTypeID",
	"EAPOLControlPrefsGetLogFlags", "EAPOLControlPrefsGetRevocationCheck", "EAPOLControlPrefsGetUseBoringSSL",
	"EAPOLIEEE80211KeyDescriptorGetInformation", "EAPOLIEEE80211KeyDescriptorGetKeyDataLength",
	"EAPOLIEEE80211KeyDescriptorGetLength", "EAPOLKeyDescriptorGetLength", "EAPOLPacketGetLength",
	"EAPOLRC4KeyDescriptorGetLength", "EAPPacketGetLength", "EAPTLSLengthIncludedPacketGetMessageLength",
	"EAPTLSSessionGetNegotiatedCipher", "EAPTLSSessionGetNegotiatedTLSProtocolVersion",
	"EAPTLSSessionGetSessionResumed", "EAPTLSSessionGetState", "EAPTLSSessionIsRevocationStatusCheckRequired",
	"EAPBoringSSLSessionGetCurrentState", "EAPBoringSSLSessionGetNegotiatedTLSVersion",
	"EAPBoringSSLSessionGetSessionResumed", "EAPOLSIMGenerationGet", "LinkAddresses_count", "isA_SecCertificate",
	"isA_SecIdentity", "memoryBufferIsComplete", "my_CFDictionaryGetBooleanValue", "my_CFEqual",
	"SIMIsOOBPseudonymSupported", "MSChap2AuthResponseValid",
};

static const char *const kSafeOneSymbols[] = {
	"EAPLogInit", "EAPOLControlPrefsInit", "EAPOLControlPrefsSynchronize", "EAPOLClientConfigurationSave",
	"EAPTLSSessionHandshake", "EAPBoringSSLSessionHandshake", "EAPTLSSecTrustEvaluate",
	"EAPTLSVerifyServerCertificateChain", "SIMAuthenticateAKA", "SIMAuthenticateGSM", "EAPSSLMemoryIORead",
	"EAPSSLMemoryIOWrite", "EAPOLControlStart", "EAPOLControlStop", "my_CFPropertyListWriteFile",
};

static const char *const kSafeNullSymbols[] = {
	"EAPCodeStr", "EAPOLPacketTypeStr", "EAPSecurityErrorString", "EAPSSLErrorString", "EAPTypeStr",
	"EAPLogGetLogHandle", "EAPOLClientConfigurationCreate", "EAPOLClientProfileCreate",
	"EAPOLClientItemIDCreateDefault", "EAPBoringSSLSessionContextCreate",
	"EAPBoringSSLSessionGetCurrentStateDescription", "EAPBoringSSLSessionGetSecTrust",
	"EAPTLSSessionCreateContext", "EAPTLSSessionGetSecTrust", "EAPSecPolicyCopy", "EAPSecIdentityListCreate",
	"LinkAddresses_create", "my_CFUUIDStringCreate",
};

static const char *const kSafeVoidSymbols[] = {
	"AKAAuthResultsRelease", "EAPBoringSSLSessionContextFree", "EAPBoringSSLSessionStop", "EAPTLSSessionClose",
	"EAPTLSSessionFreeContext", "LinkAddresses_free", "memoryBufferClear", "memoryBufferInit",
	"memoryIOClearBuffers", "memoryIOInit", "my_CFRelease", "print_bytes", "fprint_bytes",
};

static void *load_symbol(void *handle, const char *name) {
	const char *err;
	void *sym;

	(void)dlerror();
	sym = dlsym(handle, name);
	err = dlerror();
	if (err != NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err);
		return NULL;
	}
	if (sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s) returned NULL\n", name);
		return NULL;
	}
	return sym;
}

int main(int argc, char **argv) {
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : DEFAULT_FRAMEWORK_PATH;
	void *handle;
	size_t i;
	int rc = 1;

	handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	for (i = 0; i < sizeof(kAllSymbols) / sizeof(kAllSymbols[0]); ++i) {
		if (load_symbol(handle, kAllSymbols[i]) == NULL) {
			goto done;
		}
	}

	for (i = 0; i < sizeof(kDataSymbols) / sizeof(kDataSymbols[0]); ++i) {
		void *sym = load_symbol(handle, kDataSymbols[i]);
		const void *val = &val;

		if (sym == NULL) {
			goto done;
		}
		memcpy(&val, sym, sizeof(val));
		if (val != NULL) {
			fprintf(stderr, "FAIL: data %s expected NULL\n", kDataSymbols[i]);
			goto done;
		}
	}

	for (i = 0; i < sizeof(kSafeZeroSymbols) / sizeof(kSafeZeroSymbols[0]); ++i) {
		void *sym = load_symbol(handle, kSafeZeroSymbols[i]);
		int_fn fn;
		int got;

		if (sym == NULL) {
			goto done;
		}
		memcpy(&fn, &sym, sizeof(fn));
		got = fn();
		if (got != 0) {
			fprintf(stderr, "FAIL: %s returned %d, expected 0\n", kSafeZeroSymbols[i], got);
			goto done;
		}
	}

	for (i = 0; i < sizeof(kSafeOneSymbols) / sizeof(kSafeOneSymbols[0]); ++i) {
		void *sym = load_symbol(handle, kSafeOneSymbols[i]);
		int_fn fn;
		int got;

		if (sym == NULL) {
			goto done;
		}
		memcpy(&fn, &sym, sizeof(fn));
		got = fn();
		if (got != 1) {
			fprintf(stderr, "FAIL: %s returned %d, expected 1\n", kSafeOneSymbols[i], got);
			goto done;
		}
	}

	for (i = 0; i < sizeof(kSafeNullSymbols) / sizeof(kSafeNullSymbols[0]); ++i) {
		void *sym = load_symbol(handle, kSafeNullSymbols[i]);
		ptr_fn fn;
		void *got;

		if (sym == NULL) {
			goto done;
		}
		memcpy(&fn, &sym, sizeof(fn));
		got = fn();
		if (got != NULL) {
			fprintf(stderr, "FAIL: %s returned non-NULL, expected NULL\n", kSafeNullSymbols[i]);
			goto done;
		}
	}

	for (i = 0; i < sizeof(kSafeVoidSymbols) / sizeof(kSafeVoidSymbols[0]); ++i) {
		void *sym = load_symbol(handle, kSafeVoidSymbols[i]);
		void_fn fn;

		if (sym == NULL) {
			goto done;
		}
		memcpy(&fn, &sym, sizeof(fn));
		fn();
	}

	rc = 0;

done:
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose: %s\n", err != NULL ? err : "unknown error");
		return 1;
	}
	if (rc == 0) {
		puts("PASS: eap8021x_test");
	}
	return rc;
}
