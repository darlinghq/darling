// Copyright (C) 2026 Lubos Dolezel
//
// _os_feature_enabled_impl, which the os_feature_enabled() macro calls,
// lives in /usr/lib/system/libsystem_featureflags.dylib and is re-exported
// by libSystem. An unknown feature is disabled. macOS 27.0.1 gives the same
// results for these original checks (arm64 and x86_64).
//
// macOS answers YES for some features by default, e.g. Notes/TextKit2, which
// Notes needs to build its note editor. The table below holds all 32 pairs of
// black-box probe P35 with their answers, observed on macOS 26.1 arm64 only
// (x86_64 not checked). The case, prefix and NULL checks pin Darling's choice
// of an exact match and of NO for NULL; they were not probed on macOS.
//
// The prototype is not in a public header; it is inferred from callers.
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

extern bool _os_feature_enabled_impl(const char *domain, const char *feature);

static int failures;

static const struct { const char *domain, *feature; bool enabled; } p35[] = {
	{ "CFNetwork", "new_cookie_storage", false },
	{ "CFNetwork", "nw_loader_third_party_apps", false },
	{ "CoreFoundation", "CFMethodSignatureROMLogMisses", false },
	{ "CoreFoundation", "CFStringROM", true },
	{ "ExchangeSyncMac", "notesExchangeSync", true },
	{ "Foundation", "LanguageAwareStringStatisticalLocalizedStringWithFormat", false },
	{ "Foundation", "NSSwiftProcessInfo", false },
	{ "Foundation", "NSSwiftURL", true },
	{ "ICU", "longDayPeriodNames", false },
	{ "LaunchServices", "NSErrorIncludeBacktraces", false },
	{ "Link", "disableAppMetadataViaXPC", false },
	{ "Link", "viewActions", true },
	{ "Network", "disable_legacy_tls", false },
	{ "Network", "powerlog_donation", false },
	{ "Network", "request_all_svcb", false },
	{ "Network", "safebrowsing_proxy", false },
	{ "Network", "undelegated_traffic", false },
	{ "Notes", "AppShortcuts", true },
	{ "Notes", "CollapsibleSections", true },
	{ "Notes", "LockedNotesV1Neo", true },
	{ "Notes", "MacSelectionStateTracking", true },
	{ "Notes", "Math", true },
	{ "Notes", "RealtimeCollaboration", true },
	{ "Notes", "TextKit2", true },
	{ "Photos", "UniversalSearchProcessingLibraryMacOS", false },
	{ "SpotlightKnowledge", "SpotlightKnowledgePipeline", false },
	{ "SpotlightKnowledge", "SpotlightKnowledgePipelineRefactorStandalone", false },
	{ "Spotlight", "SpotlightKnowledgePreExtraction", true },
	{ "Spotlight", "VectorIndex", true },
	{ "TelephonyUtilities", "sharePlayLite", true },
	{ "UserNotifications", "UserNotificationsCoreDesktop", true },
	{ "Notes", "NoSuchFeatureForControl", false },
};

static void check(const char *name, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	failures += !ok;
}

int main(void)
{
	check("an unknown feature is disabled",
	      !_os_feature_enabled_impl("x", "y"));

	for (unsigned long i = 0; i < sizeof(p35) / sizeof(p35[0]); i++) {
		char name[128];
		snprintf(name, sizeof(name), "%s/%s is %s", p35[i].domain, p35[i].feature,
		         p35[i].enabled ? "enabled" : "disabled");
		check(name, _os_feature_enabled_impl(p35[i].domain, p35[i].feature) == p35[i].enabled);
	}
	check("a differing case (notes/TextKit2) is disabled",
	      !_os_feature_enabled_impl("notes", "TextKit2"));
	check("a prefix of a real name (Notes/TextKit) is disabled",
	      !_os_feature_enabled_impl("Notes", "TextKit"));
	check("a longer name (Notes/TextKit2X) is disabled",
	      !_os_feature_enabled_impl("Notes", "TextKit2X"));
	check("a NULL domain or feature is disabled",
	      !_os_feature_enabled_impl(NULL, "TextKit2") && !_os_feature_enabled_impl("Notes", NULL));

	void *libsystem = dlopen("/usr/lib/libSystem.B.dylib", RTLD_NOW);
	check("libSystem re-exports _os_feature_enabled_impl",
	      libsystem && dlsym(libsystem, "_os_feature_enabled_impl"));

	void *featureflags = dlopen("/usr/lib/system/libsystem_featureflags.dylib", RTLD_NOW);
	check("libsystem_featureflags exports _os_feature_enabled_impl",
	      featureflags && dlsym(featureflags, "_os_feature_enabled_impl"));

	Dl_info info;
	check("the symbol comes from libsystem_featureflags",
	      dladdr((void *)_os_feature_enabled_impl, &info)
	      && info.dli_fname
	      && strstr(info.dli_fname, "libsystem_featureflags") != NULL);

	printf("failures=%d\n", failures);
	return failures != 0;
}
