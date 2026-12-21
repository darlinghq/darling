/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <stdint.h>
#include <stdio.h>

/* Exports whose call shape, enum values or results are not fixed by public data: see "Probe data
 * needed" in the PR. They keep the export surface complete and say so on stderr (once per symbol)
 * instead of returning plausible-looking invented values. They return 0/NULL; callers that expect
 * an object (token, set, string) must handle NULL until the call shapes are probed. */
#define CEM_NEEDS_PROBE(name) \
	uintptr_t name(void); \
	uintptr_t name(void) \
	{ \
		static int reported; \
		if (!reported) { \
			reported = 1; \
			fprintf(stderr, "CoreEmoji: " #name " is not implemented (needs Mac probe data)\n"); \
		} \
		return 0; \
	}

CEM_NEEDS_PROBE(CEMCopyEmojiTokens)
CEM_NEEDS_PROBE(CEMCreateEmojiCharacterSet)
CEM_NEEDS_PROBE(CEMCreateEmojiLocaleData)
CEM_NEEDS_PROBE(CEMCreateStringByStrippingEmojiCharacters)
CEM_NEEDS_PROBE(CEMCreateStringByTranslatingEmojiCharactersToNameInString)
CEM_NEEDS_PROBE(CEMEMFSearchEngineCreateBundleForLocaleIdentifier)
CEM_NEEDS_PROBE(CEMEMFSearchEngineIsLocaleSupported)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataCopyCommonEmojiTokens)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataCreateEmojiTokensForString)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataEnableAdaptation)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataEnumerateSearchResultsInStringWithBlock)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataEnumerateSearchResultsIncludingSubstringsInStringWithBlock)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataGetLocaleIdentifier)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataGetMecabraFlags)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataRecordEmojiEngagement)
CEM_NEEDS_PROBE(CEMEmojiLocaleDataResetAdaptationDatabase)
CEM_NEEDS_PROBE(CEMEmojiTokenCopyGenmojiDescription)
CEM_NEEDS_PROBE(CEMEmojiTokenCopyName)
CEM_NEEDS_PROBE(CEMEmojiTokenCopyNameWithCount)
CEM_NEEDS_PROBE(CEMEmojiTokenCopyRelatedEmoji)
CEM_NEEDS_PROBE(CEMEmojiTokenCreateCopyRemovingModifiers)
CEM_NEEDS_PROBE(CEMEmojiTokenCreateHairStyleVariant)
CEM_NEEDS_PROBE(CEMEmojiTokenCreatePresentationVariant)
CEM_NEEDS_PROBE(CEMEmojiTokenCreateSkinToneVariant)
CEM_NEEDS_PROBE(CEMEmojiTokenCreateWithIndex)
CEM_NEEDS_PROBE(CEMEmojiTokenCreateWithLongCharacter)
CEM_NEEDS_PROBE(CEMEmojiTokenCreateWithString)
CEM_NEEDS_PROBE(CEMEmojiTokenGetGender)
CEM_NEEDS_PROBE(CEMEmojiTokenGetHairStyle)
CEM_NEEDS_PROBE(CEMEmojiTokenGetIndex)
CEM_NEEDS_PROBE(CEMEmojiTokenGetLocaleData)
CEM_NEEDS_PROBE(CEMEmojiTokenGetPresentationStyle)
CEM_NEEDS_PROBE(CEMEmojiTokenGetSkinTone)
CEM_NEEDS_PROBE(CEMEmojiTokenGetString)
CEM_NEEDS_PROBE(CEMEmojiTokenIsCommon)
CEM_NEEDS_PROBE(CEMEmojiTokenIsPerson)
CEM_NEEDS_PROBE(CEMEmojiTokenIsSupportedForLocaleAndSearchMode)
CEM_NEEDS_PROBE(CEMEmojiTokenSupportsHairStyleVariants)
CEM_NEEDS_PROBE(CEMEmojiTokenSupportsPresentationStyle)
CEM_NEEDS_PROBE(CEMEmojiTokenSupportsSkinToneVariants)
CEM_NEEDS_PROBE(CEMEmojiTokensAreEquivalent)
CEM_NEEDS_PROBE(CEMEnumerateEmojiTokensInStringWithBlock)
CEM_NEEDS_PROBE(CEMEnumerateEmojiTokensInStringWithLocaleAndBlock)
CEM_NEEDS_PROBE(CEMGetSharedEmojiCharacterSet)
CEM_NEEDS_PROBE(CEMLongCharacterIsEmoji)
CEM_NEEDS_PROBE(CEMStringContainsEmoji)
CEM_NEEDS_PROBE(CEMStringIsSingleEmoji)
