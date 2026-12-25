/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * Guest smoke test for libSMC.dylib.
 *
 * Verifies that all 141 exported C symbols resolve via dlsym (without the
 * leading Mach-O underscore) and calls only the 17 unambiguous, side-effect-free
 * stub functions. The 87 zero-initialized data symbols and ambiguous symbols
 * are checked for non-NULL resolution only and are never called or dereferenced.
 */

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef int (*stub_fn_t)(void);
_Static_assert(sizeof(stub_fn_t) == sizeof(void *), "pointer size mismatch");

struct safe_call {
	const char *name;
	int expected;
};

static const char *const k_all_symbols[] = {
	/* Group A (6) */
	"SMCCloseConnection",
	"SMCMakeUInt32Key",
	"SMCOpenConnection",
	"SMCReadKey",
	"SMCReadKeyAsNumeric",
	"SMCWriteKey",
	/* Group B1 (32) */
	"SMCAEPopulatePlatform",
	"SMCAccumGetChannelInfoForKey",
	"SMCCloseAppleSMC",
	"SMCConvertNumericToBytes",
	"SMCGetAccumStatus",
	"SMCGetAccumStatusFor",
	"SMCGetKeyFromIndex",
	"SMCGetKeyInfo",
	"SMCKextCall",
	"SMCOSAccumSampleChannel",
	"SMCOpenAppleSMC",
	"SMCOpenConnectionWithDefaultService",
	"SMCParseBytesForNumeric",
	"SMCProgramAccum",
	"SMCProgramAccum1Channel",
	"SMCProgramAccumDefaults",
	"SMCProgramAccumWithoutReset",
	"SMCReadKeyAsNumericWithKnownKeyInfo",
	"SMCReadKeyWithKnownSize",
	"SMCReadPKey",
	"SMCRegisterForNotification",
	"SMCRegisterForSubTypeNotification",
	"SMCRequestMacOSWakeFromAP",
	"SMCSetAccum1msChannels",
	"SMCSetAccum1secChannels",
	"SMCSetAccumBitShift",
	"SMCSetAccumMode",
	"SMCStartAccum",
	"SMCStopAccum",
	"SMCUnregisterForNotification",
	"SMCWriteKeyAsNumeric",
	"SMCWriteKeyWithKnownSize",
	/* Group B2 (16) */
	"AccumSetupSettingsCPU",
	"AccumSetupSettingsGPU",
	"AccumSetupSettingsHP",
	"SMCAccumCheckMinMaxSupport",
	"SMCAccumIsSupported",
	"SMCCreateAccumProgrammableChannelsDict1ms",
	"SMCCreateAccumProgrammableChannelsDict1sec",
	"SMCGetTypeDescriptionForNumericType",
	"SMCOSAccumIsSupported",
	"SMCReadBigEndianArrayToUIntMax",
	"SMCReadLittleEndianArrayToUIntMax",
	"SMCSignExtendToIntMax",
	"SMCUInt32ToString",
	"_smcNotificationCallback",
	"_unregisterForNotification",
	"getSMCQueue",
	/* Group B3 (1) */
	"AccumulatorPlatformStructLookupArray",
	/* Group C1 (10) */
	"atmamDataAccumLookupSt1ms_K17",
	"atmamDataAccumLookupSt1ms_K19",
	"atmamDataAccumLookupSt1ms_K6",
	"atmamDataAccumLookupSt1ms_K69",
	"atmamDataAccumLookupSt1ms_K84",
	"atmamDataAccumLookupSt1ms_M96",
	"atmamDataAccumLookupSt1ms_M97",
	"atmamDataAccumLookupSt1ms_k18",
	"atmamDataAccumLookupSt1ms_m87",
	"atmamDataAccumLookupSt1ms_m98",
	/* Group C2 (33) */
	"atmasDataAccumLookupSt1ms_D1",
	"atmasDataAccumLookupSt1ms_D2",
	"atmasDataAccumLookupSt1ms_D7",
	"atmasDataAccumLookupSt1ms_D7I",
	"atmasDataAccumLookupSt1ms_D8",
	"atmasDataAccumLookupSt1ms_J11",
	"atmasDataAccumLookupSt1ms_J15",
	"atmasDataAccumLookupSt1ms_J16",
	"atmasDataAccumLookupSt1ms_J16G",
	"atmasDataAccumLookupSt1ms_J17",
	"atmasDataAccumLookupSt1ms_J30",
	"atmasDataAccumLookupSt1ms_J31",
	"atmasDataAccumLookupSt1ms_J40G",
	"atmasDataAccumLookupSt1ms_J40I",
	"atmasDataAccumLookupSt1ms_J40S",
	"atmasDataAccumLookupSt1ms_J41",
	"atmasDataAccumLookupSt1ms_J44",
	"atmasDataAccumLookupSt1ms_J45",
	"atmasDataAccumLookupSt1ms_J45G",
	"atmasDataAccumLookupSt1ms_J50I",
	"atmasDataAccumLookupSt1ms_J50S",
	"atmasDataAccumLookupSt1ms_J52",
	"atmasDataAccumLookupSt1ms_J53",
	"atmasDataAccumLookupSt1ms_J64",
	"atmasDataAccumLookupSt1ms_J70",
	"atmasDataAccumLookupSt1ms_J78",
	"atmasDataAccumLookupSt1ms_J90",
	"atmasDataAccumLookupSt1ms_J92",
	"atmasDataAccumLookupSt1ms_K16",
	"atmasDataAccumLookupSt1ms_K21",
	"atmasDataAccumLookupSt1ms_K90I",
	"atmasDataAccumLookupSt1ms_K91F",
	"atmasDataAccumLookupSt1ms_K92",
	/* Group C3 (43) */
	"atmasDataAccumLookupSt1sec_D1",
	"atmasDataAccumLookupSt1sec_D2",
	"atmasDataAccumLookupSt1sec_D7",
	"atmasDataAccumLookupSt1sec_D7I",
	"atmasDataAccumLookupSt1sec_D8",
	"atmasDataAccumLookupSt1sec_J11",
	"atmasDataAccumLookupSt1sec_J15",
	"atmasDataAccumLookupSt1sec_J16",
	"atmasDataAccumLookupSt1sec_J16G",
	"atmasDataAccumLookupSt1sec_J17",
	"atmasDataAccumLookupSt1sec_J30",
	"atmasDataAccumLookupSt1sec_J31",
	"atmasDataAccumLookupSt1sec_J40G",
	"atmasDataAccumLookupSt1sec_J40I",
	"atmasDataAccumLookupSt1sec_J40S",
	"atmasDataAccumLookupSt1sec_J41",
	"atmasDataAccumLookupSt1sec_J44",
	"atmasDataAccumLookupSt1sec_J45",
	"atmasDataAccumLookupSt1sec_J45G",
	"atmasDataAccumLookupSt1sec_J50I",
	"atmasDataAccumLookupSt1sec_J50S",
	"atmasDataAccumLookupSt1sec_J52",
	"atmasDataAccumLookupSt1sec_J53",
	"atmasDataAccumLookupSt1sec_J64",
	"atmasDataAccumLookupSt1sec_J70",
	"atmasDataAccumLookupSt1sec_J78",
	"atmasDataAccumLookupSt1sec_J90",
	"atmasDataAccumLookupSt1sec_J92",
	"atmasDataAccumLookupSt1sec_K16",
	"atmasDataAccumLookupSt1sec_K17",
	"atmasDataAccumLookupSt1sec_K19",
	"atmasDataAccumLookupSt1sec_K21",
	"atmasDataAccumLookupSt1sec_K6",
	"atmasDataAccumLookupSt1sec_K69",
	"atmasDataAccumLookupSt1sec_K84",
	"atmasDataAccumLookupSt1sec_K90I",
	"atmasDataAccumLookupSt1sec_K91F",
	"atmasDataAccumLookupSt1sec_K92",
	"atmasDataAccumLookupSt1sec_M96",
	"atmasDataAccumLookupSt1sec_M97",
	"atmasDataAccumLookupSt1sec_k18",
	"atmasDataAccumLookupSt1sec_m87",
	"atmasDataAccumLookupSt1sec_m98",
};

static const struct safe_call k_safe_calls[] = {
	{ "SMCOpenConnection", 1 },
	{ "SMCCloseConnection", 1 },
	{ "SMCReadKey", 1 },
	{ "SMCReadKeyAsNumeric", 1 },
	{ "SMCWriteKey", 1 },
	{ "SMCMakeUInt32Key", 0 },
	{ "SMCAccumIsSupported", 0 },
	{ "SMCOSAccumIsSupported", 0 },
	{ "SMCAccumCheckMinMaxSupport", 0 },
	{ "SMCCreateAccumProgrammableChannelsDict1ms", 0 },
	{ "SMCCreateAccumProgrammableChannelsDict1sec", 0 },
	{ "SMCGetTypeDescriptionForNumericType", 0 },
	{ "getSMCQueue", 0 },
	{ "SMCReadBigEndianArrayToUIntMax", 0 },
	{ "SMCReadLittleEndianArrayToUIntMax", 0 },
	{ "SMCSignExtendToIntMax", 0 },
	{ "SMCUInt32ToString", 0 },
};

static void *load_symbol(void *handle, const char *name)
{
	const char *err;
	void *sym;

	(void)dlerror();
	sym = dlsym(handle, name);
	err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n",
			name, err != NULL ? err : "returned NULL");
		return NULL;
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1] != NULL)
		? argv[1]
		: "/usr/lib/libSMC.dylib";
	void *handle;
	size_t i;
	int failed = 0;

	handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n",
			path, err != NULL ? err : "returned NULL");
		return 1;
	}

	for (i = 0; i < sizeof(k_all_symbols) / sizeof(k_all_symbols[0]); i++) {
		if (load_symbol(handle, k_all_symbols[i]) == NULL) {
			failed = 1;
		}
	}

	for (i = 0; i < sizeof(k_safe_calls) / sizeof(k_safe_calls[0]); i++) {
		void *sym = load_symbol(handle, k_safe_calls[i].name);
		stub_fn_t fn = NULL;
		int rc;

		if (sym == NULL) {
			failed = 1;
			continue;
		}
		memcpy(&fn, &sym, sizeof(fn));
		rc = fn();
		if (rc != k_safe_calls[i].expected) {
			fprintf(stderr, "FAIL: %s() returned %d, expected %d\n",
				k_safe_calls[i].name, rc, k_safe_calls[i].expected);
			failed = 1;
		}
	}

	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose(%s): %s\n",
			path, err != NULL ? err : "non-zero return");
		failed = 1;
	}

	if (failed) {
		return 1;
	}

	puts("PASS: libsmc_test");
	return 0;
}
