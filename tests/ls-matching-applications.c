/* Copyright (C) 2026 Lubos Dolezel. */
#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		return 1; \
	} \
} while (0)

typedef CFArrayRef (*CopyMatching)(int session, CFIndex count, CFTypeRef *keys, CFTypeRef *values);
typedef CFTypeRef (*CopyInformation)(int session, CFTypeRef, CFStringRef);

int main(void)
{
	CopyMatching match = (CopyMatching)dlsym(RTLD_DEFAULT, "_LSCopyMatchingApplicationsWithItems");
	if (!match) {
		puts("LaunchServices application matching export unavailable");
		return 77;
	}
	CopyInformation information = (CopyInformation)dlsym(RTLD_DEFAULT, "_LSCopyApplicationInformationItem");
	const CFStringRef *pidKey = dlsym(RTLD_DEFAULT, "_kLSPIDKey");
	const CFStringRef *auditTokenKey = dlsym(RTLD_DEFAULT, "_kLSAuditTokenKey");
	CHECK(information && pidKey && auditTokenKey);
	const int session = -2;
	int pid = getpid();
	CFNumberRef pidValue = CFNumberCreate(NULL, kCFNumberIntType, &pid);
	CHECK(pidValue);

	CFTypeRef keys[] = { kCFBundleIdentifierKey, *pidKey };
	CFTypeRef values[] = { CFSTR("org.darling.probe.matching"), pidValue };
	CFArrayRef result = match(session, 2, keys, values);
	CHECK(result && CFArrayGetCount(result) == 1);
	CFTypeRef asn = CFArrayGetValueAtIndex(result, 0);
	CFTypeRef bundleID = information(session, asn, kCFBundleIdentifierKey);
	CHECK(bundleID && CFEqual(bundleID, values[0]));
	CFTypeRef applicationPID = information(session, asn, *pidKey);
	CHECK(applicationPID && CFEqual(applicationPID, pidValue));
	CFRelease(applicationPID);
	CFRelease(bundleID);
	CFRelease(result);
	CFRelease(pidValue);

	values[0] = CFSTR("org.darling.probe.no-existing-application");
	CHECK(match(session, 1, keys, values) == NULL);
	keys[0] = CFSTR("org.darling.probe.unknown-key");
	CHECK(match(session, 1, keys, values) == NULL);
	keys[0] = *auditTokenKey;
	values[0] = CFSTR("not a verified audit token");
	CHECK(match(session, 1, keys, values) == NULL);
	result = match(session, 0, NULL, NULL);
	CHECK(result && CFArrayGetCount(result) >= 1);
	CFRelease(result);
	puts("PASS running application matching by bundle identifier and PID");
	return 0;
}
