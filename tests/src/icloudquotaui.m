// CFLAGS: -Isrc/private-frameworks/iCloudQuotaUI/include -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework iCloudQuotaUI -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <iCloudQuotaUI/iCloudQuotaUI.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name, *super; } kClasses[23] = {
	{"ICQAnalytics", "NSObject"}, {"ICQDynamicUIPresenter", "NSObject"}, {"ICQInAppAction", "NSObject"},
	{"ICQInAppAlert", "NSObject"}, {"ICQInAppMessage", "NSObject"}, {"ICQInAppMessaging", "NSObject"},
	{"ICQInternetPrivacyBannerModel", "NSObject"}, {"ICQInternetPrivacyPrefPaneViewController", "NSViewController"},
	{"ICQInternetPrivacyQuotaFetcher", "NSObject"}, {"ICQInternetPrivacyQuotaInfoResponse", "AAQuotaInfoResponse"},
	{"ICQInternetPrivacyRestrictions", "NSObject"}, {"ICQInternetPrivacyViewModel", "NSObject"},
	{"ICQLinkInAppAction", "ICQInAppAction"}, {"ICQPurchase", "NSObject"}, {"ICQUIAOSUISoftLinking", "NSObject"},
	{"ICQUIINDaemonConnectionSoftLinking", "NSObject"}, {"ICQUIImageLoader", "NSObject"},
	{"ICQUpgradeFlowManager", "NSObject"}, {"ICQiCloudPurchaseStorageController", "NSObject"},
	{"_ICQUIHelperFunctions", "NSObject"}, {"_TtC13iCloudQuotaUI18ManageStorageModel", "NSObject"},
	{"_TtC13iCloudQuotaUI25DynamicUIPresenterAdapter", "NSObject"},
	{"_TtC13iCloudQuotaUI25ICQUISwiftHelperFunctions", "NSObject"},
};

static const struct { const char *name; NSString *value; } kStrings[65] = {
	{"AMSMetricsOverlayMTTopicKey", @"mtTopic"}, {"AMSMetricsOverlayMTTopicValue", @"xp_its_main"},
	{"ICQAccountManagerKey", @"icloudAccountManager"}, {"ICQBackupInfoDidChangeNotification", @"BackupInfoDidChange"},
	{"ICQBundleId", @"com.apple.icq"},
	{"ICQCurrentInAppMessageChangedNotification", @"ICQCurrentInAppMessageChangedNotification"},
	{"ICQInAppActionButtonTypeBanner", @"banner"}, {"ICQInAppActionButtonTypeKey", @"pointOfUpsell"},
	{"ICQInAppActionButtonTypePopover", @"popover"}, {"ICQInAppMessageKey", @"ICQInAppMessage"},
	{"ICQManageStorageBackupIdentifier", @"manageStorageBackup"},
	{"ICQManageStorageNativeViewHealth", @"healthSettings"},
	{"ICQManageStorageNativeViewIdentifierKey", @"identifier"},
	{"ICQManageStorageNativeViewMessages", @"messagesSettings"}, {"ICQManageStorageNativeViewSiri", @"afuiSettings"},
	{"ICQPrivateRelayFeatureID", @"networking.privacy.subscriber"},
	{"ICQQuotaDidChangeNotification", @"QuotaDidChange"}, {"ICQRecommendationsContext", @"iCloudPlusRecommendations"},
	{"ICQRecommendationsContextKey", @"context"},
	{"ICQSpyglassUniversalURL", @"https://setup.icloud.com/email/prefs/storage?root=APPLE_ACCOUNT"},
	{"ICQUIActionInfoKey", @"ACTION_INFO"}, {"ICQUIActionJoinFamilySharing", @"JOIN_FAMILY"},
	{"ICQUIActionKey", @"action"}, {"ICQUIActionLeaveFamilySharing", @"LEAVE_FAMILY_SHARING"},
	{"ICQUIActionStopFamilySharing", @"STOP_FAMILY_SHARING"}, {"ICQUIBackupsBundleID", @"com.apple.__mobilebackup__"},
	{"ICQUIDrilldownAppInfoKey", @"DRILLDOWN_APP_INFO"}, {"ICQUIInAppMessageIdentifierAirplaneMode", @"AirplaneMode"},
	{"ICQUIInAppMessageIdentifierCellularDataOff", @"CellularDataOff"},
	{"ICQUIInAppMessageIdentifierServerUnreachable", @"ServerUnreeachable"},
	{"ICQUIInAppMessageIdentifierUploadFailure", @"UploadFailure"},
	{"ICQUIInAppMessageReasonAirplaneModeOn", @"AirplaneModeOn"},
	{"ICQUIInAppMessageReasonAppSyncDisabled", @"AppSyncDisabled"},
	{"ICQUIInAppMessageReasonAuthFailure", @"AuthFailure"},
	{"ICQUIInAppMessageReasonCellularConstraintReached", @"CellularConstraintReached"},
	{"ICQUIInAppMessageReasonCellularDataOff", @"CellularDataOff"},
	{"ICQUIInAppMessageReasonLowBatteryModeOn", @"LowBatteryModeOn"},
	{"ICQUIInAppMessageReasonManageStorageDeleteAlert", @"ManageStorageDeleteAlert"},
	{"ICQUIInAppMessageReasonServerUnreachable", @"WiFiConnectivityIssues"},
	{"ICQUIInAppMessageReasonTermsNotAccepted", @"TermsNotAccepted"},
	{"ICQUIInAppMessageReasonUploadFailure", @"UploadFailure"},
	{"ICQUIInAppMessageReasoniCloudAccountMissing", @"iCloudAccountMissing"},
	{"ICQUIInAppMessageReasoniCloudAlmostFull", @"iCloudStorageAlmostFull"},
	{"ICQUIInAppMessageReasoniCloudFull", @"iCloudStorageFull"}, {"ICQUIMessagePlacementInApp", @"InApp"},
	{"ICQUIMessagePlacementInAppConcise", @"InAppConcise"},
	{"ICQUIMessagePlacementInSettingsAppDetail", @"InSettingsAppDetail"},
	{"ICQUIPathChangeStoragePlan", @"CHANGE_STORAGE_PLAN"},
	{"ICQUIPathCurrentDeviceBackup", @"CURRENT_DEVICE_BACKUP"}, {"ICQUIPathDeviceOffers", @"DEVICE_OFFERS"},
	{"ICQUIPathManageStorage", @"MANAGE_STORAGE"}, {"ICQUIPathPhotos", @"PHOTOS"},
	{"ICQUIPathStorageUpgrade", @"STORAGE_UPGRADE"}, {"ICQUIPhotosBundleID", @"com.apple.mobileslideshow"},
	{"ICQUIQueryParamNameDeviceOffers", @"deviceOffers"}, {"ICQUIQueryParamNameFramework", @"framework"},
	{"ICQUIQueryParamNamePath", @"path"}, {"ICQUIQueryParamNameRemotePresentation", @"remotePresentation"},
	{"ICQUIQueryParamValueFramework", @"dynamicUI"}, {"ICQUIQueryParamValueTrue", @"true"},
	{"ICQUISpecifierKeyAccount", @"ICQUISpecifierKeyAccount"}, {"ICQUIUpsellTriggerEventAppLaunch", @"AppLaunch"},
	{"ICQUIUpsellTriggerEventFlowManagerKey", @"flowManager"}, {"ICQUniversalLinkWithQueryStart", @"icq.icloud.com?"},
	{"ICQiCloudSettingsUniversalURL", @"https://setup.icloud.com/email/prefs/storage?root=APPLE_ACCOUNT&path=ICLOUD_SERVICE"},
};

/* 3 function stubs, then 2 guessed constants (never called). */
static const char *const kSymbols[5] = {
	"ICQInternetPrivacyViewModelStatusDescription", "NSPPrivacyProxyAccountTypeDescription",
	"NSPPrivacyProxyUserTierDecription", "ICQUIBRCellularConstraintStateDisabled",
	"ICQUIBRCellularConstraintStateEnabled",
};

static int failures;

static void expect(int ok, const char *what, const char *name)
{
	if (!ok) {
		fprintf(stderr, "FAIL %s: %s\n", what, name);
		++failures;
	}
}

/* The symbol must be found, and be defined by iCloudQuotaUI itself. */
static void *own_symbol(void *image, const void *base, const char *prefix, const char *name)
{
	char full[128];
	Dl_info info;
	snprintf(full, sizeof(full), "%s%s", prefix, name);
	void *address = dlsym(image, full);
	int ok = address && dladdr(address, &info) && info.dli_fbase == base;
	expect(ok, "export", full);
	return ok ? address : NULL;
}

static uint32_t count_exports(const struct mach_header_64 *header)
{
	const struct load_command *command = (const void *)(header + 1);
	const struct symtab_command *symtab = NULL;
	const struct segment_command_64 *text = NULL, *linkedit = NULL;
	for (uint32_t i = 0; i < header->ncmds; ++i) {
		const struct segment_command_64 *segment = (const void *)command;
		if (command->cmd == LC_SYMTAB)
			symtab = (const void *)command;
		else if (command->cmd == LC_SEGMENT_64 && !strcmp(segment->segname, SEG_TEXT))
			text = segment;
		else if (command->cmd == LC_SEGMENT_64 && !strcmp(segment->segname, SEG_LINKEDIT))
			linkedit = segment;
		command = (const void *)((const char *)command + command->cmdsize);
	}
	if (!symtab || !text || !linkedit)
		return 0;
	const char *base = (const char *)header - text->vmaddr + linkedit->vmaddr - linkedit->fileoff;
	const struct nlist_64 *symbols = (const void *)(base + symtab->symoff);
	uint32_t count = 0;
	for (uint32_t i = 0; i < symtab->nsyms; ++i) {
		uint8_t type = symbols[i].n_type;
		count += !(type & N_STAB) && (type & N_EXT) && (type & N_TYPE) != N_UNDF;
	}
	return count;
}

static void check_forwarding(id target, const char *name)
{
	expect([target performSelector:sel_registerName("icqStubProbe")] == nil, "forward", name);
}

int main(void)
{
	@autoreleasepool {
		Dl_info info;
		if (!dladdr([ICQPurchase class], &info) ||
		    !strstr(info.dli_fname, "/iCloudQuotaUI.framework/Versions/A/iCloudQuotaUI")) {
			fprintf(stderr, "FAIL image: ICQPurchase is not from iCloudQuotaUI\n");
			return 1;
		}
		void *image = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (!image) {
			fprintf(stderr, "FAIL dlopen: %s\n", dlerror());
			return 1;
		}
		/* 23 classes and 23 metaclasses, plus the 70 other symbols. */
		expect(count_exports(info.dli_fbase) == 116, "export count", "iCloudQuotaUI");

		for (size_t i = 0; i < 23; ++i) {
			const char *name = kClasses[i].name;
			Class cls = objc_getClass(name);
			expect(cls && own_symbol(image, info.dli_fbase, "OBJC_CLASS_$_", name) == cls, "class", name);
			expect(cls && own_symbol(image, info.dli_fbase, "OBJC_METACLASS_$_", name) == object_getClass(cls),
			      "metaclass", name);
			if (!cls)
				continue;
			expect(class_getSuperclass(cls) == objc_getClass(kClasses[i].super), "superclass", name);
			check_forwarding(cls, name);
			/* No init or dealloc: the view controller would need a window server. */
			id object = class_createInstance(cls, 0);
			check_forwarding(object, name);
			object_dispose(object);
		}

		for (size_t i = 0; i < 5; ++i) {
			void *address = own_symbol(image, info.dli_fbase, "", kSymbols[i]);
			if (address && i < 3)
				expect(((void *(*)(void))address)() == NULL, "stub result", kSymbols[i]);
		}

		for (size_t i = 0; i < 65; ++i) {
			NSString **address = own_symbol(image, info.dli_fbase, "", kStrings[i].name);
			if (address)
				expect([*address isEqualToString:kStrings[i].value], "string", kStrings[i].name);
		}
		dlclose(image);
	}
	if (failures) {
		fprintf(stderr, "FAIL icloudquotaui_test: %d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: icloudquotaui_test\n");
	return 0;
}
