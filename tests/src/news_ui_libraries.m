// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the names that programs import from these libraries: each library loads from its install path,
// exports every name, and its Objective-C classes can be made and answer an unknown message with nil.

#import <Foundation/Foundation.h>
#include <dlfcn.h>

#define MAC(name) "/System/Library/PrivateFrameworks/" #name ".framework/Versions/A/" #name
#define CATALYST(name) "/System/iOSSupport" MAC(name)

static int failures = 0;

static void useLibrary(const char* path, const char* const* classes, const char* const* symbols)
{
	void* library = dlopen(path, RTLD_NOW);
	if (library == NULL) {
		printf("FAIL %s: %s\n", path, dlerror());
		failures++;
		return;
	}
	for (; *symbols != NULL; symbols++) {
		if (dlsym(library, *symbols) == NULL) {
			printf("FAIL %s: no name %s\n", path, *symbols);
			failures++;
		}
	}
	for (; *classes != NULL; classes++) {
		char sym[256];
		int n = snprintf(sym, sizeof(sym), "OBJC_CLASS_$_%s", *classes);
		if (n < 0 || (size_t)n >= sizeof(sym) || dlsym(library, sym) == NULL) {
			printf("FAIL %s: no exported class symbol %s\n", path, *classes);
			failures++;
			continue;
		}
		Class cls = NSClassFromString([NSString stringWithUTF8String: *classes]);
		id object = [[cls alloc] init];
		if (object == nil) {
			printf("FAIL %s: no class %s\n", path, *classes);
			failures++;
			continue;
		}
		if ([object performSelector: NSSelectorFromString(@"anUnknownMessage")] != nil) {
			printf("FAIL %s: %s answers an unknown message\n", path, *classes);
			failures++;
		}
		[object release];
	}
}

int main(void)
{
	@autoreleasepool {
#ifdef HAVE_NEWS_SWIFT_FRAMEWORKS
		{
			static const char* const classes[] = {
			"AppEntityAssociator",
			"TSAlertArticleUnavailable",
			"TSAppDelegate",
			"TSFeedViewContext",
			"TSFrameworkAssembly",
			"TSLocalDraftsDeviceManager",
			"TSNewsActivityData",
			"TSPrefetchedArticlesFetchResult",
			"TSTodayPrewarmManager",
			NULL };
			static const char* const symbols[] = {
			"$s7NewsUI221AudioAppIntentHandlerV06handleC8Playback3forySS_tF",
			"$s7NewsUI221AudioAppIntentHandlerV5pauseyyF",
			"$s7NewsUI221AudioAppIntentHandlerVMa",
			"$s7NewsUI221AudioAppIntentHandlerVMn",
			"$s7NewsUI222ProxyContainerProviderMp",
			"$s7NewsUI222ProxyContainerProviderP011createSceneD0ypyFTq",
			"$s7NewsUI222ProxyContainerProviderP018createCarPlaySceneD0ypyFTq",
			"$s7NewsUI222ProxyContainerProviderP10assembliesSay13TeaFoundation12AssemblyType_pGvgTq",
			"$s7NewsUI222ProxyContainerProviderP16bundleAssembliesSay13TeaFoundation18BundleAssemblyType_pGvgTq",
			NULL };
			useLibrary(CATALYST(NewsUI2), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"NEAssembly",
			NULL };
			static const char* const symbols[] = {
			"$s8NewsFeed13BundleSessionVMa",
			"$s8NewsFeed13BundleSessionVMn",
			"$s8NewsFeed15CookingAssemblyC13TeaFoundation0D4TypeAAMc",
			"$s8NewsFeed15CookingAssemblyCACycfc",
			"$s8NewsFeed15CookingAssemblyCMa",
			"$s8NewsFeed24BundleSessionManagerTypeMp",
			"$s8NewsFeed25SportsLiveActivityManagerC010sceneStateF0AC13TeaFoundation05ScenehF4Type_p_tcfC",
			"$s8NewsFeed25SportsLiveActivityManagerCAA0cdeF4TypeAAWP",
			"$s8NewsFeed25SportsLiveActivityManagerCMa",
			"$s8NewsFeed29SportsLiveActivityManagerTypeMp",
			"$s8NewsFeed38BundleSubscriptionDetectionManagerTypeMp",
			NULL };
			useLibrary(CATALYST(NewsFeed), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"NAAssembly",
			NULL };
			static const char* const symbols[] = {
			"$s12NewsArticles15CookingAssemblyV13TeaFoundation0D4TypeAAMc",
			"$s12NewsArticles15CookingAssemblyVACycfC",
			"$s12NewsArticles15CookingAssemblyVMa",
			NULL };
			useLibrary(CATALYST(NewsArticles), classes, symbols);
		}
#endif
		{
			static const char* const classes[] = {
			"NAPAssembly",
			"NXAssembly",
			NULL };
			static const char* const symbols[] = {
			NULL };
			useLibrary(CATALYST(NewsPersonalization), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"NMAssembly",
			NULL };
			static const char* const symbols[] = {
			NULL };
			useLibrary(CATALYST(NewsAds), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"NYAssembly",
			NULL };
			static const char* const symbols[] = {
			NULL };
			useLibrary(CATALYST(NewsAnalytics), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"EGAssembly",
			NULL };
			static const char* const symbols[] = {
			NULL };
			useLibrary(CATALYST(NewsEngagement), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"NPAssembly",
			NULL };
			static const char* const symbols[] = {
			NULL };
			useLibrary(CATALYST(NewsSubscription), classes, symbols);
		}
		{
			static const char* const classes[] = {
			"PPMappedFeedback",
			"PPTopicQuery",
			"PPTopicStore",
			NULL };
			static const char* const symbols[] = {
			NULL };
			useLibrary(MAC(PersonalizationPortrait), classes, symbols);
		}
	}
	if (failures == 0) {
		printf("PASS news ui libraries\n");
	}
	return failures == 0 ? 0 : 1;
}
