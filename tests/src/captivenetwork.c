/* SPDX-License-Identifier: GPL-3.0-only */

/* Guest regression test for CaptiveNetwork.framework minimal plain-C stub.
 * Verifies all 103 exported C symbols resolve via dlsym, exercises the 67
 * function stubs safely, and inspects the data symbols without calling them. */

#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define DEFAULT_FRAMEWORK_PATH \
	"/System/Library/PrivateFrameworks/CaptiveNetwork.framework/Versions/A/CaptiveNetwork"

static void *load_symbol(void *handle, const char *name)
{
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
		fprintf(stderr, "FAIL: dlsym(%s): resolved to NULL\n", name);
		return NULL;
	}
	return sym;
}

static const char *const k_ptr_functions[] = {
	"CNAccountsCopy",
	"CNNetworkCopyPluginNames",
	"CNNetworkCreateWithSSIDAndBSSID",
	"CNNetworkGetBSSID",
	"CNNetworkGetInterfaceName",
	"CNNetworkGetPassword",
	"CNNetworkGetPluginBundleID",
	"CNNetworkGetSSID",
	"CNNetworkGetSSIDString",
	"CNPluginCommandCopyCurrentNetwork",
	"CNPluginCommandCopyNetworkList",
	"CNPluginCommandGetInterfaceName",
	"CNPluginCopySupportedInterfaces",
	"CNPluginMonitorEventCopyDisplayIDs",
	"CNPluginResponseCreate",
	"CNProberCreate",
	"CNProberCreateRunLoopSource",
	"CaptiveCopyWiFiLandingPageURL",
	"ServerConnectionCreate",
	"ServerConnectionGetHandlerQueue",
};

static const char *const k_zero_functions[] = {
	"CNAccountsResolve",
	"CNAccountsUse",
	"CNAuthenticateUsingTokenAccount",
	"CNDebugLaunchWebsheet",
	"CNDumpState",
	"CNEnableWebSheetLaunch",
	"CNForgetSSID",
	"CNIAmTheWebsheetApp2",
	"CNLogoff",
	"CNNetworkGetSignalStrength",
	"CNNetworkGetTypeID",
	"CNNetworkIsChosenPlugin",
	"CNNetworkIsProtected",
	"CNNetworkSetCaptive",
	"CNNetworkSetConfidence",
	"CNNetworkSetPassword",
	"CNNetworkWasAutoJoined",
	"CNNetworkWasJustJoined",
	"CNPluginCommandBindReadStream",
	"CNPluginCommandGetType",
	"CNPluginCommandGetTypeID",
	"CNPluginLogoffNetwork",
	"CNPluginMonitorStart",
	"CNPluginMonitorStop",
	"CNPluginRegister",
	"CNPluginResponseDeliver",
	"CNPluginResponseGetTypeID",
	"CNPluginResponseSetNetwork",
	"CNPluginResponseSetNetworkList",
	"CNProberGetTypeID",
	"CNPurgeCaptivePortalAuthenticationCredentials",
	"CNScanListFilterStart",
	"CNScanListFilterStop",
	"CNScrapeCredentials",
	"CNSetCaptivePortalAuthenticationCredentials",
	"CNUserInteractionIsRequired",
	"CNWebsheetNotifyComplete",
	"CNWebsheetNotifyCompleteWithOptions",
	"ServerConnectionProvideResponse",
	"ServerConnectionRelease",
	"ServerConnectionResume",
	"ServerConnectionSendCmdAck",
};

static const char *const k_null_constants[] = {
	"kCNPluginOptionDisplayName",
	"kCNSBrokenBackhaulPromptDateProperty",
	"kCNSBrokenBackhaulUseCellularProperty",
	"kCNSCaptiveBypassProperty",
	"kCNSCaptiveNetworkProperty",
	"kCNSCaptiveNetworkWebSheetLoginDateProperty",
	"kCNSCaptivePortalAPIProperty",
	"kCNSCaptivePortalCanExtendSessionProperty",
	"kCNSCaptivePortalClientAuthenticationURLProperty",
	"kCNSCaptivePortalSessionExpirationProperty",
	"kCNSCaptivePortalUserPortalURLProperty",
	"kCNSCaptivePortalVenueInfoURLProperty",
	"kCNSDisabledByCaptiveProperty",
	"kCNSDisabledByCaptiveReasonProperty",
	"kCNSIsWhitelistedCaptiveNetworkProperty",
	"kCNSNetworkWasCaptiveProperty",
	"kCNSWebsheetInfoPropertyCarPlayAndInternet",
	"kCNSWebsheetInfoPropertyInterfaceName",
	"kCNSWebsheetInfoPropertySSID",
	"kCNSWebsheetInfoPropertyURL",
	"kCNSWhitelistedCaptiveNetworkProbeDateProperty",
	"kCNStateAPIState",
	"kCNStateAuthReply",
	"kCNStateBusy",
	"kCNStateDisabled",
	"kCNStateKey",
	"kCNStateRedirect",
	"kCNStateStage",
	"kCNStateTokenAuthResult",
	"kCNStateURL",
	"kCNStateWaitingOnUI",
	"kCNUserInteractionRequirementNotifyKey",
	"kCNWebSheetOptionsRedirectURLType",
};

static int check_portal_functions(void *handle)
{
	const void *(*copy_info)(const void *);
	const void *(*copy_ifaces)(void);
	unsigned char (*mark_offline)(const void *);
	unsigned char (*mark_online)(const void *);
	unsigned char (*set_ssids)(const void *);
	void *sym;

	sym = load_symbol(handle, "__CNCopyCurrentNetworkInfo");
	if (sym == NULL)
		return 1;
	memcpy(&copy_info, &sym, sizeof(copy_info));
	if (copy_info(NULL) != NULL) {
		fprintf(stderr, "FAIL: __CNCopyCurrentNetworkInfo(NULL) != NULL\n");
		return 1;
	}

	sym = load_symbol(handle, "__CNCopySupportedInterfaces");
	if (sym == NULL)
		return 1;
	memcpy(&copy_ifaces, &sym, sizeof(copy_ifaces));
	if (copy_ifaces() != NULL) {
		fprintf(stderr, "FAIL: __CNCopySupportedInterfaces() != NULL\n");
		return 1;
	}

	sym = load_symbol(handle, "__CNMarkPortalOffline");
	if (sym == NULL)
		return 1;
	memcpy(&mark_offline, &sym, sizeof(mark_offline));
	if (mark_offline(NULL) != 0) {
		fprintf(stderr, "FAIL: __CNMarkPortalOffline(NULL) != 0\n");
		return 1;
	}

	sym = load_symbol(handle, "__CNMarkPortalOnline");
	if (sym == NULL)
		return 1;
	memcpy(&mark_online, &sym, sizeof(mark_online));
	if (mark_online(NULL) != 0) {
		fprintf(stderr, "FAIL: __CNMarkPortalOnline(NULL) != 0\n");
		return 1;
	}

	sym = load_symbol(handle, "__CNSetSupportedSSIDs");
	if (sym == NULL)
		return 1;
	memcpy(&set_ssids, &sym, sizeof(set_ssids));
	if (set_ssids(NULL) != 0) {
		fprintf(stderr, "FAIL: __CNSetSupportedSSIDs(NULL) != 0\n");
		return 1;
	}

	return 0;
}

static int check_data_symbols(void *handle)
{
	static const unsigned char expected_ver_str[] = "CaptiveNetwork-1.0.0";
	double ver_num = 0.0;
	const void *val;
	void *sym;
	size_t i;

	if (load_symbol(handle, "CNSClientCNSClient_subsystem") == NULL)
		return 1;

	sym = load_symbol(handle, "CaptiveNetworkVersionNumber");
	if (sym == NULL)
		return 1;
	memcpy(&ver_num, sym, sizeof(ver_num));
	if (ver_num != 1.0) {
		fprintf(stderr, "FAIL: CaptiveNetworkVersionNumber = %f\n", ver_num);
		return 1;
	}

	sym = load_symbol(handle, "CaptiveNetworkVersionString");
	if (sym == NULL)
		return 1;
	if (memcmp(sym, expected_ver_str, sizeof(expected_ver_str)) != 0) {
		fprintf(stderr, "FAIL: CaptiveNetworkVersionString mismatch\n");
		return 1;
	}

	for (i = 0; i < sizeof(k_null_constants) / sizeof(k_null_constants[0]); i++) {
		sym = load_symbol(handle, k_null_constants[i]);
		if (sym == NULL)
			return 1;
		val = NULL;
		memcpy(&val, sym, sizeof(val));
		if (val != NULL) {
			fprintf(stderr, "FAIL: %s != NULL\n", k_null_constants[i]);
			return 1;
		}
	}

	return 0;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1) ? argv[1] : DEFAULT_FRAMEWORK_PATH;
	void *handle;
	size_t i;
	int status = 0;

	handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, dlerror());
		return 1;
	}

	for (i = 0; i < sizeof(k_ptr_functions) / sizeof(k_ptr_functions[0]); i++) {
		void *(*fn)(void);
		void *sym = load_symbol(handle, k_ptr_functions[i]);
		if (sym == NULL) {
			status = 1;
			goto out;
		}
		memcpy(&fn, &sym, sizeof(fn));
		if (fn() != NULL) {
			fprintf(stderr, "FAIL: %s() != NULL\n", k_ptr_functions[i]);
			status = 1;
			goto out;
		}
	}

	for (i = 0; i < sizeof(k_zero_functions) / sizeof(k_zero_functions[0]); i++) {
		uintptr_t (*fn)(void);
		void *sym = load_symbol(handle, k_zero_functions[i]);
		if (sym == NULL) {
			status = 1;
			goto out;
		}
		memcpy(&fn, &sym, sizeof(fn));
		if (fn() != 0) {
			fprintf(stderr, "FAIL: %s() != 0\n", k_zero_functions[i]);
			status = 1;
			goto out;
		}
	}

	if (check_portal_functions(handle) != 0 || check_data_symbols(handle) != 0) {
		status = 1;
		goto out;
	}

out:
	if (dlclose(handle) != 0) {
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, dlerror());
		return 1;
	}

	if (status != 0)
		return 1;

	puts("PASS: captivenetwork_test");
	return 0;
}
