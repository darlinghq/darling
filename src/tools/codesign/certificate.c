/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "certificate.h"

#include <CommonCrypto/CommonDigest.h>
#include <Security/SecBase.h>
#include <Security/SecCode.h>
#include <Security/SecCertificate.h>
#include <Security/SecIdentity.h>
#include <Security/SecItem.h>
#include <Security/SecKeychain.h>
#include <Security/SecStaticCode.h>
#include <errno.h>
#include <libproc.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/codesign.h>

#include "../../buildtools/adhoc-sign.h"
#include "bundle.h"

#ifndef PROC_PIDREGIONPATHINFO2
#define PROC_PIDREGIONPATHINFO2 22   /* <sys/proc_info.h> has it only for PRIVATE: the next region that is a mapped file */
#endif

static void report_status(const char* subject, const char* operation, OSStatus status) {
	char message[256];
	CFStringRef description = SecCopyErrorMessageString(status, NULL);
	if (!description || !CFStringGetCString(description, message, sizeof(message), kCFStringEncodingUTF8))
		snprintf(message, sizeof(message), "OSStatus %d", (int)status);
	if (description)
		CFRelease(description);
	fprintf(stderr, "%s: %s: %s\n", subject, operation, message);
}

static bool fingerprint_query(const char* selector) {
	return strlen(selector) == CC_SHA1_DIGEST_LENGTH * 2 &&
	       strspn(selector, "0123456789abcdefABCDEF") == CC_SHA1_DIGEST_LENGTH * 2;
}

static int match_certificate(SecCertificateRef certificate, CFStringRef selector, const char* fingerprint) {
	if (fingerprint) {
		CFDataRef der = SecCertificateCopyData(certificate);
		if (!der)
			return 0;

		unsigned char digest[CC_SHA1_DIGEST_LENGTH];
		char encoded[CC_SHA1_DIGEST_LENGTH * 2 + 1];
		CFIndex length = CFDataGetLength(der);
		bool valid_length = length >= 0 && (uint64_t)length <= UINT32_MAX;
		if (valid_length)
			CC_SHA1(CFDataGetBytePtr(der), (CC_LONG)length, digest);
		CFRelease(der);
		if (!valid_length)
			return 0;

		for (size_t i = 0; i < sizeof(digest); ++i)
			snprintf(encoded + i * 2, 3, "%02x", (unsigned)digest[i]);
		return strcasecmp(encoded, fingerprint) == 0 ? 2 : 0;
	}

	CFStringRef common_name = NULL;
	if (SecCertificateCopyCommonName(certificate, &common_name) != errSecSuccess || !common_name)
		return 0;

	int match = 0;
	if (CFEqual(common_name, selector))
		match = 2;
	else if (CFStringFind(common_name, selector, 0).location != kCFNotFound)
		match = 1;
	CFRelease(common_name);
	return match;
}

static SecIdentityRef select_identity(const char* selector, const char* keychain_path) {
	SecKeychainRef keychain = NULL;
	CFArrayRef search_list = NULL;
	CFTypeRef matches = NULL;
	SecCertificateRef selected_certificate = NULL;
	SecIdentityRef selected = NULL;
	CFStringRef name = CFStringCreateWithCString(NULL, selector, kCFStringEncodingUTF8);
	if (!name || CFStringGetLength(name) == 0) {
		fprintf(stderr, "codesign: invalid signing identity\n");
		if (name)
			CFRelease(name);
		return NULL;
	}

	const void* keys[] = { kSecClass, kSecMatchLimit, kSecReturnRef, kSecMatchSearchList };
	const void* values[] = { kSecClassIdentity, kSecMatchLimitAll, kCFBooleanTrue, NULL };
	if (keychain_path) {
		OSStatus status = SecKeychainOpen(keychain_path, &keychain);
		if (status != errSecSuccess) {
			report_status(keychain_path, "unable to open keychain", status);
			goto done;
		}
		const void* keychains[] = { keychain };
		search_list = CFArrayCreate(NULL, keychains, 1, &kCFTypeArrayCallBacks);
		if (!search_list)
			goto done;
		values[3] = search_list;
	}

	CFDictionaryRef query = CFDictionaryCreate(NULL, keys, values, keychain_path ? 4 : 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!query)
		goto done;
	OSStatus status = SecItemCopyMatching(query, &matches);
	CFRelease(query);
	if (status == errSecItemNotFound) {
		fprintf(stderr, "%s: no matching signing identity found\n", selector);
		goto done;
	}
	if (status != errSecSuccess || !matches || CFGetTypeID(matches) != CFArrayGetTypeID()) {
		report_status(selector, "unable to search for signing identities",
			status != errSecSuccess ? status : errSecInternalComponent);
		goto done;
	}

	const char* fingerprint = fingerprint_query(selector) ? selector : NULL;
	int best = 0;
	bool ambiguous = false;
	for (CFIndex i = 0; i < CFArrayGetCount(matches); ++i) {
		SecIdentityRef identity = (SecIdentityRef)CFArrayGetValueAtIndex(matches, i);
		SecCertificateRef certificate = NULL;
		if (CFGetTypeID(identity) != SecIdentityGetTypeID() ||
		    SecIdentityCopyCertificate(identity, &certificate) != errSecSuccess)
			continue;

		int match = match_certificate(certificate, name, fingerprint);
		if (match > best) {
			best = match;
			ambiguous = false;
			if (selected_certificate)
				CFRelease(selected_certificate);
			selected_certificate = certificate;
			selected = identity;
		} else {
			if (match != 0 && match == best && !CFEqual(certificate, selected_certificate))
				ambiguous = true;
			CFRelease(certificate);
		}
	}

	if (ambiguous) {
		fprintf(stderr, "%s: ambiguous signing identity, specify the certificate SHA-1 fingerprint\n", selector);
		selected = NULL;
	} else if (!selected) {
		fprintf(stderr, "%s: no matching signing identity found\n", selector);
	} else {
		CFRetain(selected);
	}

done:
	if (selected_certificate)
		CFRelease(selected_certificate);
	if (matches)
		CFRelease(matches);
	if (search_list)
		CFRelease(search_list);
	if (keychain)
		CFRelease(keychain);
	CFRelease(name);
	return selected;
}

SecCodeSignerRef certificate_create_signer(const char* identity, const char* keychain,
                                          const char* identifier, int timestamp,
                                          const uint8_t* entitlements, size_t entitlements_length,
                                          uint32_t preserve_metadata, const uint32_t* code_flags) {
	CFTypeRef selected = strcmp(identity, "-") == 0 ? CFRetain(kCFNull) : select_identity(identity, keychain);
	if (!selected)
		return NULL;

	CFMutableDictionaryRef parameters = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	SecCodeSignerRef signer = NULL;
	if (!parameters)
		goto done;
	CFDictionarySetValue(parameters, kSecCodeSignerIdentity, selected);
	if (preserve_metadata) {
		int64_t bits = preserve_metadata;
		CFNumberRef value = CFNumberCreate(NULL, kCFNumberSInt64Type, &bits);
		if (!value)
			goto done;
		CFDictionarySetValue(parameters, kSecCodeSignerPreserveMetadata, value);
		CFRelease(value);
	}
	if (code_flags) {
		int64_t bits = *code_flags;
		CFNumberRef value = CFNumberCreate(NULL, kCFNumberSInt64Type, &bits);
		if (!value)
			goto done;
		CFDictionarySetValue(parameters, kSecCodeSignerFlags, value);
		CFRelease(value);
	}
	if (timestamp >= 0)
		CFDictionarySetValue(parameters, kSecCodeSignerRequireTimestamp, timestamp ? kCFBooleanTrue : kCFBooleanFalse);
	if (identifier) {
		CFStringRef value = CFStringCreateWithCString(NULL, identifier, kCFStringEncodingUTF8);
		if (!value) {
			fprintf(stderr, "codesign: invalid signing identifier\n");
			goto done;
		}
		CFDictionarySetValue(parameters, kSecCodeSignerIdentifier, value);
		CFRelease(value);
	}

	if (entitlements) {
		/* Security expects the embedded XML slot, including its network-order header. */
		uint8_t header[8];
		if (entitlements_length > UINT32_MAX - sizeof(header) || entitlements_length > LONG_MAX - sizeof(header)) {
			fprintf(stderr, "codesign: entitlements are too large\n");
			goto done;
		}
		uint32_t total = (uint32_t)(entitlements_length + sizeof(header));
		header[0] = 0xfa;
		header[1] = 0xde;
		header[2] = 0x71;
		header[3] = 0x71;
		header[4] = (uint8_t)(total >> 24);
		header[5] = (uint8_t)(total >> 16);
		header[6] = (uint8_t)(total >> 8);
		header[7] = (uint8_t)total;

		CFMutableDataRef blob = CFDataCreateMutable(NULL, (CFIndex)total);
		if (!blob)
			goto done;
		CFDataAppendBytes(blob, header, sizeof(header));
		CFDataAppendBytes(blob, entitlements, (CFIndex)entitlements_length);
		CFDictionarySetValue(parameters, kSecCodeSignerEntitlements, blob);
		CFRelease(blob);
	}

	OSStatus status = SecCodeSignerCreate(parameters, kSecCSSignGenerateEntitlementDER, &signer);
	if (status != errSecSuccess)
		report_status(identity, "unable to create certificate signer", status);

done:
	if (parameters)
		CFRelease(parameters);
	CFRelease(selected);
	return signer;
}

static OSStatus open_code_at_offset(const char* path, size_t offset, SecStaticCodeRef* code) {
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const uint8_t*)path, strlen(path), false);
	if (!url)
		return errSecParam;
	OSStatus status = errSecAllocate;
	if (!offset) {
		status = SecStaticCodeCreateWithPath(url, kSecCSDefaultFlags, code);
	} else if (offset > INT_MAX) {
		status = errSecParam;
	} else {
		int slice_offset = (int)offset;
		CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &slice_offset);
		if (number) {
			const void* key = kSecCodeAttributeUniversalFileOffset;
			const void* value = number;
			CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1,
				&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
			if (attributes) {
				status = SecStaticCodeCreateWithPathAndAttributes(url, kSecCSDefaultFlags, attributes, code);
				CFRelease(attributes);
			}
			CFRelease(number);
		}
	}
	CFRelease(url);
	return status;
}

static OSStatus open_code(const char* path, SecStaticCodeRef* code) {
	return open_code_at_offset(path, 0, code);
}

void certificate_display(const char* path, size_t offset, bool show_authorities) {
	SecStaticCodeRef code = NULL;
	CFDictionaryRef info = NULL;
	if (open_code_at_offset(path, offset, &code) == errSecSuccess) {
		SecCodeCopySigningInformation(code, kSecCSSigningInformation, &info);
		CFRelease(code);
	}

	char buffer[1024];
	if (info && show_authorities) {
		CFArrayRef chain = CFDictionaryGetValue(info, kSecCodeInfoCertificates);
		for (CFIndex index = 0; chain && index < CFArrayGetCount(chain); ++index) {
			SecCertificateRef certificate = (SecCertificateRef)CFArrayGetValueAtIndex(chain, index);
			CFStringRef common_name = NULL;
			if (SecCertificateCopyCommonName(certificate, &common_name) == errSecSuccess && common_name) {
				if (CFStringGetCString(common_name, buffer, sizeof(buffer), kCFStringEncodingUTF8))
					fprintf(stderr, "Authority=%s\n", buffer);
				CFRelease(common_name);
			}
		}
	}

	CFStringRef team = info ? CFDictionaryGetValue(info, kSecCodeInfoTeamIdentifier) : NULL;
	if (team && CFStringGetCString(team, buffer, sizeof(buffer), kCFStringEncodingUTF8))
		fprintf(stderr, "TeamIdentifier=%s\n", buffer);
	else
		fprintf(stderr, "TeamIdentifier=not set\n");
	if (info)
		CFRelease(info);
}

int certificate_sign(SecCodeSignerRef signer, const char* path, int (*prepare)(const char* path)) {
	SecStaticCodeRef code = NULL;
	OSStatus status = open_code(path, &code);
	if (status == errSecSuccess) {
		if (prepare && prepare(path) != 0) {
			CFRelease(code);
			return -1;
		}
		status = SecCodeSignerAddSignature(signer, code, kSecCSDefaultFlags);
		CFRelease(code);
	}
	if (status == errSecSuccess)
		return 0;
	report_status(path, "certificate signing failed", status);
	return -1;
}

int certificate_verify(const char* path, char* error, size_t error_size) {
	SecStaticCodeRef code = NULL;
	OSStatus status = open_code(path, &code);
	if (status == errSecSuccess) {
		status = SecStaticCodeCheckValidity(code, kSecCSCheckAllArchitectures | kSecCSCheckNestedCode, NULL);
		CFRelease(code);
	}
	if (status == errSecSuccess)
		return 0;
	char message[256];
	CFStringRef description = SecCopyErrorMessageString(status, NULL);
	if (!description || !CFStringGetCString(description, message, sizeof(message), kCFStringEncodingUTF8))
		snprintf(message, sizeof(message), "OSStatus %d", (int)status);
	if (description)
		CFRelease(description);
	snprintf(error, error_size, "%s: certificate signature verification failed: %s", path, message);
	return -1;
}

SecRequirementRef certificate_create_requirement(const char* value) {
	struct adhoc_buffer file = { 0 };
	struct stat st;
	const uint8_t* bytes = (const uint8_t*)value + 1;
	size_t length = strlen(value) - (*value == '=');
	if (*value != '=') {
		if (adhoc_read_file(value, &file, &st) != 0) {
			fprintf(stderr, "invalid requirement specification\n");
			return NULL;
		}
		bytes = file.data;
		length = file.length;
	}

	static const uint8_t compiled[] = { 0xfa, 0xde, 0x0c, 0x00 };
	SecRequirementRef requirement = NULL;
	CFErrorRef errors = NULL;
	if (length >= sizeof(compiled) && memcmp(bytes, compiled, sizeof(compiled)) == 0) {
		CFDataRef data = CFDataCreate(NULL, bytes, (CFIndex)length);
		SecRequirementCreateWithData(data, kSecCSDefaultFlags, &requirement);
		CFRelease(data);
	} else {
		CFStringRef text = CFStringCreateWithBytes(NULL, bytes, (CFIndex)length, kCFStringEncodingUTF8, false);
		if (text) {
			SecRequirementCreateWithStringAndErrors(text, kSecCSDefaultFlags, &errors, &requirement);
			CFRelease(text);
		}
	}
	free(file.data);
	if (!requirement) {
		fprintf(stderr, "error: invalid or corrupted code requirement(s)\n");
		CFDictionaryRef info = errors ? CFErrorCopyUserInfo(errors) : NULL;
		CFStringRef syntax = info ? CFDictionaryGetValue(info, kSecCFErrorRequirementSyntax) : NULL;
		char message[1024];
		if (syntax && CFStringGetCString(syntax, message, sizeof(message), kCFStringEncodingUTF8))
			fprintf(stderr, "Requirement syntax error(s):\n%s", message);
		if (info)
			CFRelease(info);
	}
	if (errors)
		CFRelease(errors);
	return requirement;
}

int certificate_test_requirement(const char* path, SecRequirementRef requirement) {
	SecStaticCodeRef code = NULL;
	OSStatus status = open_code(path, &code);
	if (status == errSecSuccess) {
		status = SecStaticCodeCheckValidity(code, kSecCSCheckAllArchitectures | kSecCSBasicValidateOnly, requirement);
		CFRelease(code);
	}
	if (status == errSecSuccess)
		return 1;
	if (status == errSecCSReqFailed)
		return 0;
	report_status(path, "cannot test the requirement", status);
	return -1;
}

static OSStatus open_process(pid_t pid, SecCodeRef* code) {
	OSStatus status = errSecAllocate;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &pid);
	const void* key = kSecGuestAttributePid;
	const void* value = number;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (attributes) {
		status = SecCodeCopyGuestWithAttributes(NULL, attributes, kSecCSDefaultFlags, code);
		CFRelease(attributes);
	}
	CFRelease(number);
	return status;
}

static int report_process(const char* name, OSStatus status) {
	if (status == errSecCSStaticCodeChanged)
		fprintf(stderr, "%s: the code on disk does not match what is running\n", name);
	else if (status == errSecCSUnsigned)
		fprintf(stderr, "%s: code object is not signed at all\n", name);
	else if (status == errSecCSSignatureFailed)
		fprintf(stderr, "%s: invalid signature (code or signature have been modified)\n", name);
	else if (status > errSecErrnoBase && status <= errSecErrnoLimit)
		fprintf(stderr, "%s: %s\n", name, strerror(status - errSecErrnoBase));
	else
		report_status(name, "cannot check the process", status);
	return -1;
}

int certificate_process_path(const char* name, pid_t pid, char path[PATH_MAX]) {
	SecCodeRef code = NULL;
	CFURLRef url = NULL;
	OSStatus status = open_process(pid, &code);
	if (status == errSecSuccess) {
		status = SecCodeCopyPath(code, kSecCSDefaultFlags, &url);
		CFRelease(code);
	}
	if (status == errSecSuccess && !CFURLGetFileSystemRepresentation(url, true, (UInt8*)path, PATH_MAX))
		status = errSecParam;
	if (url)
		CFRelease(url);
	return status == errSecSuccess ? 0 : report_process(name, status);
}

/* whether process @p pid still runs from the file that is at its path now: the name of a mapping follows the file when that is renamed or removed */
static bool runs_current_file(pid_t pid) {
	char path[PROC_PIDPATHINFO_MAXSIZE];
	struct proc_regionwithpathinfo region;
	uint64_t address = 0;
	if (proc_pidpath(pid, path, sizeof(path)) <= 0)
		return false;
	while (proc_pidinfo(pid, PROC_PIDREGIONPATHINFO2, address, &region, sizeof(region)) == sizeof(region)) {
		if (strcmp(region.prp_vip.vip_path, path) == 0)
			return true;
		address = region.prp_prinfo.pri_address + region.prp_prinfo.pri_size;
	}
	return false;
}

int certificate_verify_process(const char* name, pid_t pid, bool full, SecRequirementRef requirement) {
	SecCodeRef code = NULL;
	SecStaticCodeRef file = NULL;
	SecRequirementRef designated = NULL;
	uint8_t cdhash[CS_CDHASH_LEN];
	int result = 1;
	OSStatus status = open_process(pid, &code);

	/*
	 * A process has no recorded hash if its code was not signed when it started. The framework then has nothing to compare the file
	 * with, and a valid file that has taken the place of the unsigned one would pass.
	 */
	if (status == errSecSuccess && csops(pid, CS_OPS_CDHASH, cdhash, sizeof(cdhash)) != 0)
		status = errno == EBADEXEC ? errSecCSUnsigned : errSecErrnoBase + errno;
	if (status == errSecSuccess)
		status = SecCodeCheckValidity(code, kSecCSDefaultFlags, NULL);
	/*
	 * The recorded hash is that of the CodeDirectory. The code pages need not have been checked against it when they were loaded, so check
	 * those of the file; that says something about the process only if it runs from this file and not from one with other pages.
	 */
	if (status == errSecSuccess)
		status = SecCodeCopyStaticCode(code, kSecCSDefaultFlags, &file);
	if (status == errSecSuccess)
		status = SecStaticCodeCheckValidity(file, kSecCSDoNotValidateResources, NULL);
	if (status == errSecSuccess && !runs_current_file(pid)) {
		fprintf(stderr, "%s: the program was replaced after it started, so the code that is running cannot be checked\n", name);
		result = -1;
		goto done;
	}
	if (status == errSecSuccess && full) {
		char path[PATH_MAX], error[BUNDLE_ERROR_SIZE];
		struct code_hashes hashes;
		if (certificate_process_path(name, pid, path) != 0) {
			result = -1;
			goto done;
		}
		if (code_verify(path, &hashes, error) != 0) {
			fprintf(stderr, "%s: %s\n", name, error);
			result = -1;
			goto done;
		}
		status = SecCodeCopyDesignatedRequirement(file, kSecCSDefaultFlags, &designated);
	}
	if (status == errSecSuccess && full) {
		fprintf(stderr, "%s: dynamically valid\n%s: valid on disk\n", name, name);
		status = SecCodeCheckValidity(code, kSecCSDefaultFlags, designated);
		if (status == errSecSuccess) {
			fprintf(stderr, "%s: satisfies its Designated Requirement\n", name);
		} else if (status == errSecCSReqFailed) {
			fprintf(stderr, "%s: does not satisfy its designated Requirement\n", name);
			status = errSecSuccess;
			result = 0;
		}
	}
	if (status == errSecSuccess && requirement) {
		status = SecCodeCheckValidity(code, kSecCSDefaultFlags, requirement);
		if (status == errSecSuccess && full) {
			fprintf(stderr, "%s: explicit requirement satisfied\n", name);
		} else if (status == errSecCSReqFailed) {
			fprintf(stderr, "test-requirement: code failed to satisfy specified code requirement(s)\n");
			status = errSecSuccess;
			result = 0;
		}
	}
	if (status != errSecSuccess)
		result = report_process(name, status);

done:
	if (designated)
		CFRelease(designated);
	if (file)
		CFRelease(file);
	if (code)
		CFRelease(code);
	return result;
}
