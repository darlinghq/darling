// CFLAGS: -framework CloudKit
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// CloudKit.framework re-exports /usr/lib/swift/libswiftCloudKit.dylib: the Swift symbols that applications bind to
// CloudKit resolve through the CloudKit image.
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
// dlsym through a handle also sees symbols of plain dependencies, so only the load command proves a re-export.
static int reexports_overlay(void)
{
	const char *suffix = "/CloudKit.framework/Versions/A/CloudKit";
	size_t sl = strlen(suffix);
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *n = _dyld_get_image_name(i);
		size_t nl = n ? strlen(n) : 0;
		if (nl < sl || strcmp(n + nl - sl, suffix) != 0)
			continue;
		const struct mach_header_64 *mh = (const struct mach_header_64 *) _dyld_get_image_header(i);
		const struct load_command *lc = (const struct load_command *) (mh + 1);
		for (uint32_t c = 0; c < mh->ncmds; c++) {
			if (lc->cmd == LC_REEXPORT_DYLIB) {
				const struct dylib_command *dc = (const struct dylib_command *) lc;
				if (strcmp((const char *) dc + dc->dylib.name.offset, "/usr/lib/swift/libswiftCloudKit.dylib") == 0)
					return 1;
			}
			lc = (const struct load_command *) ((const char *) lc + lc->cmdsize);
		}
	}
	return 0;
}
#endif

int main(void)
{
	int failures = 0;
	void *ck = dlopen("/System/Library/Frameworks/CloudKit.framework/CloudKit", RTLD_LAZY);
	if (!ck) {
		printf("FAIL: dlopen CloudKit: %s\n", dlerror());
		return 1;
	}
#ifdef __LP64__
	if (!reexports_overlay()) {
		printf("FAIL: CloudKit has no LC_REEXPORT_DYLIB for the Swift overlay\n");
		failures++;
	}
	// CKRecord.ID(recordName:zoneID:), the CKRecordKeyValueSetting subscript setter, CKRecord(recordType:recordID:)
	// and Data: CKRecordValueProtocol.
	const char *symbols[] = {
		"$sSo10CKRecordIDC8CloudKitE10recordName04zoneB0ABSS_So0a4ZoneB0CtcfC",
		"$sSo23CKRecordKeyValueSettingP8CloudKitEyAC0aC8Protocol_pSgSScis",
		"$sSo8CKRecordC8CloudKitE10recordType0D2IDABSS_So0aF0CtcfC",
		"$s10Foundation4DataV8CloudKit21CKRecordValueProtocolADWP",
	};
	for (unsigned i = 0; i < sizeof symbols / sizeof *symbols; i++) {
		if (!dlsym(ck, symbols[i])) {
			printf("FAIL: %s not found through CloudKit: %s\n", symbols[i], dlerror());
			failures++;
		}
	}
#endif
	if (failures == 0)
		printf("PASS: CloudKit re-exports the Swift overlay\n");
	return failures != 0;
}
