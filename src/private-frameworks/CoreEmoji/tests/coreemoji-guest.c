/* Copyright (C) 2026 Darling Developers. Guest test: dlopen the installed framework and check that
 * every export in the SDK stub is present. Signatures are unknown (see PROVENANCE.md), so nothing is
 * called. Build with the Darling toolchain, run inside a prefix. */
#include <dlfcn.h>
#include <stdio.h>

static const char* const names[] = {
	"CEMCopyEmojiTokens",
	"CEMCreateEmojiCharacterSet",
	"CEMCreateEmojiLocaleData",
	"CEMCreateStringByStrippingEmojiCharacters",
	"CEMCreateStringByTranslatingEmojiCharactersToNameInString",
	"CEMEMFSearchEngineCreateBundleForLocaleIdentifier",
	"CEMEMFSearchEngineIsLocaleSupported",
	"CEMEmojiLocaleDataCopyCommonEmojiTokens",
	"CEMEmojiLocaleDataCreateEmojiTokensForString",
	"CEMEmojiLocaleDataEnableAdaptation",
	"CEMEmojiLocaleDataEnumerateSearchResultsInStringWithBlock",
	"CEMEmojiLocaleDataEnumerateSearchResultsIncludingSubstringsInStringWithBlock",
	"CEMEmojiLocaleDataGetLocaleIdentifier",
	"CEMEmojiLocaleDataGetMecabraFlags",
	"CEMEmojiLocaleDataRecordEmojiEngagement",
	"CEMEmojiLocaleDataResetAdaptationDatabase",
	"CEMEmojiTokenCopyGenmojiDescription",
	"CEMEmojiTokenCopyName",
	"CEMEmojiTokenCopyNameWithCount",
	"CEMEmojiTokenCopyRelatedEmoji",
	"CEMEmojiTokenCreateCopyRemovingModifiers",
	"CEMEmojiTokenCreateHairStyleVariant",
	"CEMEmojiTokenCreatePresentationVariant",
	"CEMEmojiTokenCreateSkinToneVariant",
	"CEMEmojiTokenCreateWithIndex",
	"CEMEmojiTokenCreateWithLongCharacter",
	"CEMEmojiTokenCreateWithString",
	"CEMEmojiTokenGetGender",
	"CEMEmojiTokenGetHairStyle",
	"CEMEmojiTokenGetIndex",
	"CEMEmojiTokenGetLocaleData",
	"CEMEmojiTokenGetPresentationStyle",
	"CEMEmojiTokenGetSkinTone",
	"CEMEmojiTokenGetString",
	"CEMEmojiTokenIsCommon",
	"CEMEmojiTokenIsPerson",
	"CEMEmojiTokenIsSupportedForLocaleAndSearchMode",
	"CEMEmojiTokenSupportsHairStyleVariants",
	"CEMEmojiTokenSupportsPresentationStyle",
	"CEMEmojiTokenSupportsSkinToneVariants",
	"CEMEmojiTokensAreEquivalent",
	"CEMEnumerateEmojiTokensInStringWithBlock",
	"CEMEnumerateEmojiTokensInStringWithLocaleAndBlock",
	"CEMGetSharedEmojiCharacterSet",
	"CEMLongCharacterIsEmoji",
	"CEMStringContainsEmoji",
	"CEMStringIsSingleEmoji",
};

int main(void)
{
	void* h = dlopen("/System/Library/PrivateFrameworks/CoreEmoji.framework/CoreEmoji", RTLD_NOW);
	if (!h) { printf("FAIL dlopen: %s\n", dlerror()); return 3; }
	int missing = 0;
	for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (!dlsym(h, names[i])) {
			printf("FAIL missing export %s\n", names[i]);
			missing++;
		}
	}
	printf(missing ? "FAIL: %d\n" : "PASS: CoreEmoji exports\n", missing);
	return missing != 0;
}
