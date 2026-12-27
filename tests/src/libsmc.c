/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * Guest smoke test for libSMC.dylib.
 *
 * Verifies that all 141 exported C symbols resolve via dlsym (without the
 * leading Mach-O underscore), and calls the 54 stub functions. The 87
 * zero-initialized data symbols are never called or dereferenced.
 */

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef int (*stub_fn_t)(void);
_Static_assert(sizeof(stub_fn_t) == sizeof(void *), "pointer size mismatch");

struct stub_call {
	const char *name;
	int expected;
};

static const char *const k_data_symbols[] = {
	/* Lookup array (1) */
	"AccumulatorPlatformStructLookupArray",
	/* atmam 1ms lookup data (10) */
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
	/* atmas 1ms lookup data (33) */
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
	/* atmas 1sec lookup data (43) */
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

static const struct stub_call k_functions[] = {
	{ "SMCAEPopulatePlatform", 1 },
	{ "SMCAccumGetChannelInfoForKey", 1 },
	{ "SMCCloseAppleSMC", 1 },
	{ "SMCCloseConnection", 1 },
	{ "SMCConvertNumericToBytes", 1 },
	{ "SMCGetAccumStatus", 1 },
	{ "SMCGetAccumStatusFor", 1 },
	{ "SMCGetKeyFromIndex", 1 },
	{ "SMCGetKeyInfo", 1 },
	{ "SMCKextCall", 1 },
	{ "SMCOSAccumSampleChannel", 1 },
	{ "SMCOpenAppleSMC", 1 },
	{ "SMCOpenConnection", 1 },
	{ "SMCOpenConnectionWithDefaultService", 1 },
	{ "SMCParseBytesForNumeric", 1 },
	{ "SMCProgramAccum", 1 },
	{ "SMCProgramAccum1Channel", 1 },
	{ "SMCProgramAccumDefaults", 1 },
	{ "SMCProgramAccumWithoutReset", 1 },
	{ "SMCReadKey", 1 },
	{ "SMCReadKeyAsNumeric", 1 },
	{ "SMCReadKeyAsNumericWithKnownKeyInfo", 1 },
	{ "SMCReadKeyWithKnownSize", 1 },
	{ "SMCReadPKey", 1 },
	{ "SMCRegisterForNotification", 1 },
	{ "SMCRegisterForSubTypeNotification", 1 },
	{ "SMCRequestMacOSWakeFromAP", 1 },
	{ "SMCSetAccum1msChannels", 1 },
	{ "SMCSetAccum1secChannels", 1 },
	{ "SMCSetAccumBitShift", 1 },
	{ "SMCSetAccumMode", 1 },
	{ "SMCStartAccum", 1 },
	{ "SMCStopAccum", 1 },
	{ "SMCUnregisterForNotification", 1 },
	{ "SMCWriteKey", 1 },
	{ "SMCWriteKeyAsNumeric", 1 },
	{ "SMCWriteKeyWithKnownSize", 1 },
	{ "AccumSetupSettingsCPU", 0 },
	{ "AccumSetupSettingsGPU", 0 },
	{ "AccumSetupSettingsHP", 0 },
	{ "SMCAccumCheckMinMaxSupport", 0 },
	{ "SMCAccumIsSupported", 0 },
	{ "SMCCreateAccumProgrammableChannelsDict1ms", 0 },
	{ "SMCCreateAccumProgrammableChannelsDict1sec", 0 },
	{ "SMCGetTypeDescriptionForNumericType", 0 },
	{ "SMCMakeUInt32Key", 0 },
	{ "SMCOSAccumIsSupported", 0 },
	{ "SMCReadBigEndianArrayToUIntMax", 0 },
	{ "SMCReadLittleEndianArrayToUIntMax", 0 },
	{ "SMCSignExtendToIntMax", 0 },
	{ "SMCUInt32ToString", 0 },
	{ "_smcNotificationCallback", 0 },
	{ "_unregisterForNotification", 0 },
	{ "getSMCQueue", 0 },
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

	for (i = 0; i < sizeof(k_data_symbols) / sizeof(k_data_symbols[0]); i++) {
		if (load_symbol(handle, k_data_symbols[i]) == NULL) {
			failed = 1;
		}
	}

	for (i = 0; i < sizeof(k_functions) / sizeof(k_functions[0]); i++) {
		void *sym = load_symbol(handle, k_functions[i].name);
		stub_fn_t fn = NULL;
		int rc;

		if (sym == NULL) {
			failed = 1;
			continue;
		}
		memcpy(&fn, &sym, sizeof(fn));
		rc = fn();
		if (rc != k_functions[i].expected) {
			fprintf(stderr, "FAIL: %s() returned %d, expected %d\n",
				k_functions[i].name, rc, k_functions[i].expected);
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
