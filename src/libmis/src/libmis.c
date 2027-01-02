// Copyright (C) 2026 Lubos Dolezel
//
// libmis: reads provisioning profiles (the .mobileprovision files of development and distribution signing). A
// profile is a CMS signed message whose content is a property list; the functions of this library create a
// profile object from the message and hand out the values of the property list.
//
// This is not a documented API. What is implemented follows the call shapes of its callers (the creation function
// takes a reserved first argument that is 0 and the message data second; the other functions take the profile)
// and the documented keys of the property list. Nothing of the signature is checked: the message is decoded and
// the signers are not evaluated, so every profile that decodes is accepted.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFRuntime.h>
#include <Security/CMSDecoder.h>
#include <dispatch/dispatch.h>
#include <stdbool.h>

typedef struct __MISProfile* MISProfileRef;

struct __MISProfile {
	CFRuntimeBase base;
	CFDataRef data;           // the message as given
	CFDictionaryRef values;   // the property list of the message content
};

static CFTypeID gMISProfileTypeID;

static void profile_finalize(CFTypeRef cf) {
	MISProfileRef profile = (MISProfileRef)cf;
	if (profile->data)
		CFRelease(profile->data);
	if (profile->values)
		CFRelease(profile->values);
}

static CFStringRef profile_copy_debug_description(CFTypeRef cf) {
	MISProfileRef profile = (MISProfileRef)cf;
	return CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("<MISProfile %p: %@>"), cf, profile->values);
}

static const CFRuntimeClass kMISProfileClass = {
	0, "MISProfile", NULL, NULL, profile_finalize, NULL, NULL, NULL, profile_copy_debug_description,
};

static CFTypeID profile_type_id(void) {
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		gMISProfileTypeID = _CFRuntimeRegisterClass(&kMISProfileClass);
	});
	return gMISProfileTypeID;
}

// the content of the CMS message as a property list dictionary, or NULL
static CFDictionaryRef copy_message_values(CFDataRef message) {
	CMSDecoderRef decoder = NULL;
	CFDataRef content = NULL;
	CFDictionaryRef values = NULL;

	if (CMSDecoderCreate(&decoder) != errSecSuccess)
		return NULL;
	if (CMSDecoderUpdateMessage(decoder, CFDataGetBytePtr(message), (size_t)CFDataGetLength(message)) == errSecSuccess &&
	    CMSDecoderFinalizeMessage(decoder) == errSecSuccess &&
	    CMSDecoderCopyContent(decoder, &content) == errSecSuccess && content) {
		CFPropertyListRef plist = CFPropertyListCreateWithData(kCFAllocatorDefault, content, kCFPropertyListImmutable, NULL, NULL);
		if (plist && CFGetTypeID(plist) == CFDictionaryGetTypeID())
			values = (CFDictionaryRef)plist;
		else if (plist)
			CFRelease(plist);
	}
	if (content)
		CFRelease(content);
	CFRelease(decoder);
	return values;
}

// The profile of the message in @p data, or NULL when it is not a CMS message with a property list dictionary.
// The first argument is reserved by the callers, which pass 0. The caller owns the result.
MISProfileRef MISProfileCreateWithData(void* reserved, CFDataRef data) {
	(void)reserved;
	if (!data || CFGetTypeID(data) != CFDataGetTypeID())
		return NULL;
	CFDictionaryRef values = copy_message_values(data);
	if (!values)
		return NULL;
	MISProfileRef profile = (MISProfileRef)_CFRuntimeCreateInstance(kCFAllocatorDefault, profile_type_id(),
		sizeof(struct __MISProfile) - sizeof(CFRuntimeBase), NULL);
	if (!profile) {
		CFRelease(values);
		return NULL;
	}
	profile->data = CFRetain(data);
	profile->values = values;
	return profile;
}

// The message the profile was created from; the caller owns the result.
CFDataRef MISProfileCreateDataRepresentation(MISProfileRef profile) {
	return profile && profile->data ? CFRetain(profile->data) : NULL;
}

// The value of a key of the profile's property list (not retained), or NULL.
CFTypeRef MISProfileGetValue(MISProfileRef profile, CFStringRef key) {
	if (!profile || !key)
		return NULL;
	return CFDictionaryGetValue(profile->values, key);
}

static CFTypeRef typed_value(MISProfileRef profile, CFStringRef key, CFTypeID type) {
	CFTypeRef value = MISProfileGetValue(profile, key);
	return value && CFGetTypeID(value) == type ? value : NULL;
}

static bool boolean_value(MISProfileRef profile, CFStringRef key) {
	CFTypeRef value = typed_value(profile, key, CFBooleanGetTypeID());
	return value && CFBooleanGetValue(value);
}

CFStringRef MISProvisioningProfileGetName(MISProfileRef profile) {
	return typed_value(profile, CFSTR("Name"), CFStringGetTypeID());
}

CFStringRef MISProvisioningProfileGetUUID(MISProfileRef profile) {
	return typed_value(profile, CFSTR("UUID"), CFStringGetTypeID());
}

CFDateRef MISProvisioningProfileGetCreationDate(MISProfileRef profile) {
	return typed_value(profile, CFSTR("CreationDate"), CFDateGetTypeID());
}

CFDateRef MISProvisioningProfileGetExpirationDate(MISProfileRef profile) {
	return typed_value(profile, CFSTR("ExpirationDate"), CFDateGetTypeID());
}

CFArrayRef MISProvisioningProfileGetProvisionedDevices(MISProfileRef profile) {
	return typed_value(profile, CFSTR("ProvisionedDevices"), CFArrayGetTypeID());
}

CFArrayRef MISProvisioningProfileGetDeveloperCertificates(MISProfileRef profile) {
	return typed_value(profile, CFSTR("DeveloperCertificates"), CFArrayGetTypeID());
}

CFDictionaryRef MISProvisioningProfileGetEntitlements(MISProfileRef profile) {
	return typed_value(profile, CFSTR("Entitlements"), CFDictionaryGetTypeID());
}

// The team prefixes of the application identifiers; the caller owns the result.
CFArrayRef MISProvisioningProfileCopyApplicationIdentifierPrefixes(MISProfileRef profile) {
	CFTypeRef value = typed_value(profile, CFSTR("ApplicationIdentifierPrefix"), CFArrayGetTypeID());
	return value ? CFRetain(value) : NULL;
}

bool MISProvisioningProfileProvisionsAllDevices(MISProfileRef profile) {
	return boolean_value(profile, CFSTR("ProvisionsAllDevices"));
}

bool MISProvisioningProfileIsForLocalProvisioning(MISProfileRef profile) {
	return boolean_value(profile, CFSTR("LocalProvision"));
}

bool MISProvisioningProfileIsAppleInternalProfile(MISProfileRef profile) {
	return boolean_value(profile, CFSTR("AppleInternalProfile"));
}
