// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The Swift names that the Home application imports from Home, HomeUI and HomeAccessoryControlUI.
// An argument names a directory to load the frameworks from instead of the system.
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *const names_HomeAccessoryControlUI[] = {
	"$s22HomeAccessoryControlUI0bC0V18ViewSizeConstraintV6allows4sizeSbAC0eF0O_tF",
	"$s22HomeAccessoryControlUI0bC0V18ViewSizeConstraintVMa",
	"$s22HomeAccessoryControlUI0bC0V8ViewSizeO5largeyA2EmFWC",
	"$s22HomeAccessoryControlUI0bC0V8ViewSizeOMa",
	"$s22HomeAccessoryControlUI0bC14ViewControllerC010test_firstC5Frame3forSo6CGRectVSgAA6DeviceV0C0V4KindO9PrimitiveO_tF",
	"$s22HomeAccessoryControlUI0bC14ViewControllerC010test_firstC5FrameySo6CGRectVSgSbAA6DeviceV0C0VXEF",
	"$s22HomeAccessoryControlUI0bC14ViewControllerC07dismisscE08animated10completionySb_yycSgtFTj",
	"$s22HomeAccessoryControlUI0bC14ViewControllerC28test_performanceTestingEndedyyFZ",
	"$s22HomeAccessoryControlUI0bC14ViewControllerC33test_prepareForPerformanceTestingyyFZ",
	"$s22HomeAccessoryControlUI0bC14ViewControllerCMn",
	"$s22HomeAccessoryControlUI0C8ViewTypeO11largeSwitchyA2CmFWC",
	"$s22HomeAccessoryControlUI0C8ViewTypeOMa",
	"$s22HomeAccessoryControlUI0C8ViewTypeOMn",
	"$s22HomeAccessoryControlUI0C8ViewTypeOSQAAMc",
	"$s22HomeAccessoryControlUI6DeviceV0C0V14sizeConstraintAA0bC0V08ViewSizeG0Vvg",
	"$s22HomeAccessoryControlUI6DeviceV0C0V17preferredViewTypeAA0cgH0OSgvg",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4kindAE4KindOvg",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4KindO9primitiveAG9PrimitiveOvg",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4KindO9PrimitiveO11incrementalyA2ImFWC",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4KindO9PrimitiveO6binaryyA2ImFWC",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4KindO9PrimitiveOMa",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4KindO9PrimitiveOSQAAMc",
	"$s22HomeAccessoryControlUI6DeviceV0C0V4KindOMa",
	"$s22HomeAccessoryControlUI6DeviceV0C0VMa",
	"$s22HomeAccessoryControlUI6DeviceV0C6ModuleV8controls2inSayAC0C0VGSayAEG_tFZ",
	"$s22HomeAccessoryControlUI6DeviceV0C6ModuleVMn",
	"$sSo6CGRectV22HomeAccessoryControlUIE6centerSo7CGPointVvg",
	0
};

static const char *const names_HomeUI[] = {
	"$s6HomeUI16DashboardContextC014speakersAndTVsC04with3forACSSSg_So6HMHomeCtFZTj",
	"$s6HomeUI16DashboardContextC04homeC03forACSo6HMHomeC_tFZTj",
	"$s6HomeUI16DashboardContextC04roomC03for2inACSo6HMRoomC_So6HMHomeCtFZTj",
	"$s6HomeUI16DashboardContextC06allowsA10NavigationSbvgTj",
	"$s6HomeUI16DashboardContextC06scenesC04with3forACSSSg_So6HMHomeCtFZTj",
	"$s6HomeUI16DashboardContextC07camerasC04with3forACSSSg_So6HMHomeCtFZTj",
	"$s6HomeUI16DashboardContextC08categoryC03for2in4roomACSo20HFAccessoryTypeGroupC_So6HMHomeCSo6HMRoomCSgtFZTj",
	"$s6HomeUI16DashboardContextC08overrideC5TitleSSSgvgTj",
	"$s6HomeUI16DashboardContextC18accessoryTypeGroupSo011HFAccessoryfG0CSgvgTj",
	"$s6HomeUI16DashboardContextC19shouldHideForGuestsSbvgTj",
	"$s6HomeUI16DashboardContextC27typeDescriptionForAnalyticsSSSgvgTj",
	"$s6HomeUI16DashboardContextC4homeSo6HMHomeCvg",
	"$s6HomeUI16DashboardContextC4roomSo6HMRoomCSgvg",
	"$s6HomeUI16DashboardContextC51accessoryRepresentableHasStandardTileRepresentationySbSo011HFAccessoryF0_pFTj",
	"$s6HomeUI16DashboardContextCMa",
	"$s6HomeUI16DashboardContextCMn",
	"$s6HomeUI23AccessoryControlsHelperC14controlModules3forSay0ac7ControlB06DeviceV0I6ModuleVGSo24HFAccessoryRepresentable_p_tFZ",
	"$s6HomeUI23AccessoryControlsHelperCMa",
	"$s6HomeUI24SidebarTabElementBuilderV015shouldUseCustomD13BarAppearanceSbvg",
	"$s6HomeUI24SidebarTabElementBuilderV07homeAppD10IdentifierSo06HFHomehdI0avg",
	"$s6HomeUI24SidebarTabElementBuilderV11createRooms4withSayACG0A9DataModel13StateSnapshotV_tFZ",
	"$s6HomeUI24SidebarTabElementBuilderV11DefaultTabsSaySo09HFHomeAppD10IdentifieraGvgZ",
	"$s6HomeUI24SidebarTabElementBuilderV16createCategories4with4homeSayACG0A9DataModel13StateSnapshotV_So6HMHomeCtFZ",
	"$s6HomeUI24SidebarTabElementBuilderV18navigationBarClassSo012UINavigationH0Cmvg",
	"$s6HomeUI24SidebarTabElementBuilderV19createBaseLevelTabs4withSayACGSo6HMHomeC_tFZ",
	"$s6HomeUI24SidebarTabElementBuilderV23accessibilityIdentifierSSvg",
	"$s6HomeUI24SidebarTabElementBuilderV23shouldHideNavigationBarSbvg",
	"$s6HomeUI24SidebarTabElementBuilderV2idSSvg",
	"$s6HomeUI24SidebarTabElementBuilderV4from4homeACSgSo09HFHomeAppD10Identifiera_So6HMHomeCtcfC",
	"$s6HomeUI24SidebarTabElementBuilderV4kindAC4KindOvg",
	"$s6HomeUI24SidebarTabElementBuilderV4KindO10automationyAESbcAEmFWC",
	"$s6HomeUI24SidebarTabElementBuilderV4KindO4homeyA2EmFWC",
	"$s6HomeUI24SidebarTabElementBuilderV4KindO4roomyAE10Foundation4UUIDVcAEmFWC",
	"$s6HomeUI24SidebarTabElementBuilderV4KindO5learnyA2EmFWC",
	"$s6HomeUI24SidebarTabElementBuilderV4KindO8categoryyAE10Foundation4UUIDVcAEmFWC",
	"$s6HomeUI24SidebarTabElementBuilderV4KindOMa",
	"$s6HomeUI24SidebarTabElementBuilderV5titleSSvg",
	"$s6HomeUI24SidebarTabElementBuilderV7tabIconSo7UIImageCSgvg",
	"$s6HomeUI24SidebarTabElementBuilderVMa",
	"$s6HomeUI24SidebarTabElementBuilderVMn",
	"$s6HomeUI28DashboardPresentationManagerC6sharedACvgZ",
	"$s6HomeUI28DashboardPresentationManagerC8delegateAA0cdE8Delegate_pSgvsTj",
	"$s6HomeUI28DashboardPresentationManagerCMa",
	"$s6HomeUI36DashboardPresentationManagerDelegateMp",
	"$s6HomeUI36DashboardPresentationManagerDelegateP24didUpdateDashboarContext09dashboardJ0yAA0cJ0C_tFTq",
	"$s6HomeUI38ActionSetAccessoryPickerViewControllerC06actionD7Builder8delegateACSo08HFActiondJ0C_AA0cdefgH8Delegate_pSgtcfc",
	"$s6HomeUI38ActionSetAccessoryPickerViewControllerCMa",
	"$s6HomeUI39DataModelAccessoryControlViewControllerCMa",
	0
};

static const char *const names_Home[] = {
	"$s4Home14NAFutureHelperO12continuationyxSo0B0CyxGYaKRlzClFZ",
	"$s4Home14NAFutureHelperO12continuationyxSo0B0CyxGYaKRlzClFZTu",
	"$s4Home14NAFutureHelperO17futureOnMainActor10descriptor4withSo0B0CyxGSSSg_xyYaKScMYcctRlzClFZ",
	"$sSo18HFActionSetBuilderC4HomeE3add06actionC0ySo0aC0C_tF",
	"$sSo24HFAccessoryRepresentableP4HomeE17containedServicesShySo9HMServiceCGvg",
	0
};

static const struct {
	const char *library;
	const char *const *names;
} libraries[] = {
	{"HomeAccessoryControlUI", names_HomeAccessoryControlUI},
	{"HomeUI", names_HomeUI},
	{"Home", names_Home},
};

// Swift classes of HomeUI that have an Objective-C name of their own
static const char *const classes[][2] = {
	{"HUDashboardContext", "NSObject"},
	{"HUAccessoryControlsHelper", "NSObject"},
	{"HUDashboardPresentationManager", "NSObject"},
	{"HUActionSetAccessoryPickerViewController", "HUItemCollectionViewController"},
};

int main(int argc, char **argv)
{
	int failures = 0;
	void *homeui_handle = NULL;
	for (unsigned i = 0; i < sizeof(libraries) / sizeof(libraries[0]); i++) {
		const char *name = libraries[i].library;
		char path[1024];
		if (argc > 1)
			snprintf(path, sizeof(path), "%s/%s.framework/%s", argv[1], name, name);
		else
			snprintf(path, sizeof(path), "/System/iOSSupport/System/Library/PrivateFrameworks/%s.framework/%s", name, name);
		void *handle = dlopen(path, RTLD_NOW);
		if (!handle) {
			printf("FAIL dlopen %s: %s\n", name, dlerror());
			failures++;
			continue;
		}
		if (strcmp(name, "HomeUI") == 0)
			homeui_handle = handle;
		int wanted = 0, missing = 0;
		for (const char *const *symbol = libraries[i].names; *symbol; symbol++, wanted++) {
			if (!dlsym(handle, *symbol)) {
				printf("FAIL %s lacks %s\n", name, *symbol);
				missing++;
			}
		}
		printf("%s: %d of %d names\n", name, wanted - missing, wanted);
		failures += missing;
	}
	// Swift ABI ProtocolContextDescriptorFlags bit 0 (ContextDescriptorFlags bit 16): 1 = Any (non-class-bound), 0 = Class.
	// Note: not yet verified directly on macOS 26; inferred from 5-word indirect existential passed to the setter at runtime.
	if (homeui_handle) {
		const uint32_t *proto_flags = dlsym(homeui_handle, "$s6HomeUI36DashboardPresentationManagerDelegateMp");
		if (!proto_flags || ((*proto_flags >> 16) & 1u) != 1u) {
			printf("FAIL DashboardPresentationManagerDelegate class constraint: flags=0x%08x, wanted bit 16 == 1 (Any)\n",
				proto_flags ? *proto_flags : 0u);
			failures++;
		}
	}
	for (unsigned i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		Class cls = objc_getClass(classes[i][0]);
		const char *superclass = cls && class_getSuperclass(cls) ? class_getName(class_getSuperclass(cls)) : "(none)";
		if (strcmp(superclass, classes[i][1]) != 0) {
			printf("FAIL class %s: superclass %s, wanted %s\n", classes[i][0], superclass, classes[i][1]);
			failures++;
		}
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
