/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Every name of the Swift API of Settings that applications import. */

#include <dlfcn.h>
#include <stdio.h>

static const char *const names[] = {
	"$s8Settings0A10SearchItemC12setLocalized5title15forLocalizationySS_SStF",
	"$s8Settings0A10SearchItemC12setLocalized7keyword7atIndex15forLocalizationySS_SiSStF",
	"$s8Settings0A10SearchItemC5title12localization12searchAnchor8keywordsACSS_S2SSaySSGSgtcfc",
	"$s8Settings0A10SearchItemC5titleSDyS2SGvg",
	"$s8Settings0A10SearchItemC6anchorSSSgvg",
	"$s8Settings0A10SearchItemC8keywordsSaySDyS2SGGSgvg",
	"$s8Settings0A10SearchItemCMa",
	"$s8Settings0A10SearchItemCMn",
	"$s8Settings0A14NavigationPathCMa",
	"$s8Settings0A14NavigationPathCMn",
	"$s8Settings0A17ExtensionHostViewV10controllerAcA0abcD10ControllerC_tcfC",
	"$s8Settings0A17ExtensionHostViewV7SwiftUI0D0AAMc",
	"$s8Settings0A17ExtensionHostViewVACycfC",
	"$s8Settings0A17ExtensionHostViewVMa",
	"$s8Settings0A17ExtensionHostViewVMn",
	"$s8Settings0A22ExtensionAccessoryViewV15accessoryObjectAA0acD8Protocol_pSgvg",
	"$s8Settings0A22ExtensionAccessoryViewV19extensionIdentifier9sceneName10completionACSgSS_SSySbctYacfC",
	"$s8Settings0A22ExtensionAccessoryViewV19extensionIdentifier9sceneName10completionACSgSS_SSySbctYacfCTu",
	"$s8Settings0A22ExtensionAccessoryViewVMa",
	"$s8Settings0A22ExtensionAccessoryViewVMn",
	"$s8Settings0A27ExtensionHostViewControllerC12beginHosting_8delegate24initializationParameters10completionyAA0aB0C_AA0aC18NavigationProtocol_AA0a7PrivatecM0pAA014InitializationJ0CSgyAA0anM0_pSgctFTj",
	"$s8Settings0A27ExtensionHostViewControllerC6sharedACvgZ",
	"$s8Settings0A27ExtensionHostViewControllerCMa",
	"$s8Settings0A27ExtensionHostViewControllerCMn",
	"$s8Settings0A7ServiceC11isAvailableyyyAA16AvailabilityTypeOcFTj",
	"$s8Settings0A7ServiceC15getSidebarItemsyyySayAA0D4ItemCGcFTj",
	"$s8Settings0A7ServiceC18getSidebarSectionsyyySayAA0D7SectionCGcFTj",
	"$s8Settings0A7ServiceC7openURLyySo5NSURLCFTj",
	"$s8Settings0A7ServiceC_8delegateAcA0A9ExtensionC_AA0a4HostB8Provider_pSgtcfc",
	"$s8Settings0A7ServiceCMa",
	"$s8Settings0A7ServiceCMn",
	"$s8Settings0A9ExtensionC0A10AttributesO10urlSchemesyA2EmFWC",
	"$s8Settings0A9ExtensionC0A10AttributesO16hasPersonalitiesyA2EmFWC",
	"$s8Settings0A9ExtensionC0A10AttributesO19searchTermsFileNameyA2EmFWC",
	"$s8Settings0A9ExtensionC0A10AttributesO20providesSidebarItemsyA2EmFWC",
	"$s8Settings0A9ExtensionC0A10AttributesO25providesAvailabilityCheckyA2EmFWC",
	"$s8Settings0A9ExtensionC0A10AttributesO38allowsXAppleSystemPreferencesURLSchemeyA2EmFWC",
	"$s8Settings0A9ExtensionC0A10AttributesOMa",
	"$s8Settings0A9ExtensionC26UIExtensionPointIdentifierSSvgZ",
	"$s8Settings0A9ExtensionC2idSSvg",
	"$s8Settings0A9ExtensionC4iconSo6ISIconCvg",
	"$s8Settings0A9ExtensionC4nameSSvg",
	"$s8Settings0A9ExtensionC6bundleSo8NSBundleCSgvg",
	"$s8Settings0A9ExtensionC9attribute6forKeyxSgAC0A10AttributesO_tlF",
	"$s8Settings0A9ExtensionC9attribute6forKeyxSgSS_tlF",
	"$s8Settings0A9ExtensionCMa",
	"$s8Settings0A9ExtensionCMn",
	"$s8Settings0A9ExtensionCs23CustomStringConvertibleAAMc",
	"$s8Settings0A9ExtensionCyACSo24_EXExtensionRepresenting_pcfc",
	"$s8Settings11SidebarItemC10badgeCountSiSgvgTj",
	"$s8Settings11SidebarItemC13flexibleWidthSbvgTj",
	"$s8Settings11SidebarItemC20iconUTTypeIdentifierSSSgvg",
	"$s8Settings11SidebarItemC4icon7SwiftUI5ImageVSgvgTj",
	"$s8Settings11SidebarItemC4name7subtext4uuid20iconUTTypeIdentifierACSS_SSSgS2Stcfc",
	"$s8Settings11SidebarItemC4name7subtext4uuid5image17withFlexibleWidthACSS_SSSgSSSo7NSImageCSbtcfC",
	"$s8Settings11SidebarItemC4name7subtext4uuidACSS_SSSgSStcfc",
	"$s8Settings11SidebarItemC4nameSSSgvg",
	"$s8Settings11SidebarItemC4uuidSSvg",
	"$s8Settings11SidebarItemC5imageSo7NSImageCSgvgTj",
	"$s8Settings11SidebarItemC7subtextSSSgvg",
	"$s8Settings11SidebarItemC7tooltipSSSgvgTj",
	"$s8Settings11SidebarItemCMa",
	"$s8Settings11SidebarItemCMn",
	"$s8Settings13AEDescCodableC9asDescPtrSPySo0B0VGvgTj",
	"$s8Settings13AEDescCodableCMa",
	"$s8Settings13AEDescCodableCMn",
	"$s8Settings13AEDescCodableCyACSgSPySo0B0VGcfc",
	"$s8Settings14SidebarSectionC5labelSSSgvg",
	"$s8Settings14SidebarSectionC7contentSayAA0B4ItemCGvgTj",
	"$s8Settings15NavigationTokenC09isEqualToC4PathySbACFTj",
	"$s8Settings15NavigationTokenC10iconUTTypeSSSgvg",
	"$s8Settings15NavigationTokenC14navigationPathAA0abE0CSgvg",
	"$s8Settings15NavigationTokenC16hasPushedContentSbvg",
	"$s8Settings15NavigationTokenC5titleSSSgvg",
	"$s8Settings15NavigationTokenC6isRootSbvg",
	"$s8Settings15NavigationTokenC8iconDataSo6NSDataCSgvg",
	"$s8Settings15NavigationTokenCMn",
	"$s8Settings16AvailabilityTypeO11descriptionSSvg",
	"$s8Settings16AvailabilityTypeOMn",
	"$s8Settings21TitlebarConfigurationC11imageLabelsSaySSGSgvgTj",
	"$s8Settings21TitlebarConfigurationC12imageSymbolsSaySSGSgvgTj",
	"$s8Settings21TitlebarConfigurationC5titleSSSgvgTj",
	"$s8Settings21TitlebarConfigurationC8subtitleSSSgvgTj",
	"$s8Settings21TitlebarConfigurationCMn",
	"$s8Settings24InitializationParametersC14itemIdentifier6anchor14navigationPath12contentWidth4roleACSSSg_AiA15NavigationTokenCSg12CoreGraphics7CGFloatVSgAItcfc",
	"$s8Settings24InitializationParametersCMa",
	"$s8Settings3LogC6notice_8function4file4lineySS_s12StaticStringVAISitFTj",
	"$s8Settings3LogC6sharedACvgZ",
	"$s8Settings3LogCMa"
};

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/System/Library/PrivateFrameworks/Settings.framework/Settings";
	void *library = dlopen(path, RTLD_NOW);
	int missing = 0, total = sizeof(names) / sizeof(names[0]);
	if (!library) {
		printf("FAIL %s\n", dlerror());
		return 1;
	}
	for (int i = 0; i < total; i++) {
		if (!dlsym(library, names[i])) {
			printf("FAIL missing %s\n", names[i]);
			missing++;
		}
	}
	printf("%s %d of %d names\n", missing ? "FAIL" : "PASS", total - missing, total);
	return missing != 0;
}
