/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <NaturalLanguage/NaturalLanguage.h>

// The documentation gives no string values. "en" and "und" are what macOS 26.7.3 and 10.14.4 report
// (black-box observation). All the other values are inferred, not read from macOS: the BCP 47 language
// subtag, "nb" (Bokmal) for Norwegian, and for Chinese the script subtags zh-Hans and zh-Hant (RFC 5646).
// Test: tests/src/naturallanguage_placeholder.m
NLLanguage const NLLanguageAmharic = @"am";
NLLanguage const NLLanguageArabic = @"ar";
NLLanguage const NLLanguageArmenian = @"hy";
NLLanguage const NLLanguageBengali = @"bn";
NLLanguage const NLLanguageBulgarian = @"bg";
NLLanguage const NLLanguageBurmese = @"my";
NLLanguage const NLLanguageCatalan = @"ca";
NLLanguage const NLLanguageCherokee = @"chr";
NLLanguage const NLLanguageCroatian = @"hr";
NLLanguage const NLLanguageCzech = @"cs";
NLLanguage const NLLanguageDanish = @"da";
NLLanguage const NLLanguageDutch = @"nl";
NLLanguage const NLLanguageEnglish = @"en";
NLLanguage const NLLanguageFinnish = @"fi";
NLLanguage const NLLanguageFrench = @"fr";
NLLanguage const NLLanguageGeorgian = @"ka";
NLLanguage const NLLanguageGerman = @"de";
NLLanguage const NLLanguageGreek = @"el";
NLLanguage const NLLanguageGujarati = @"gu";
NLLanguage const NLLanguageHebrew = @"he";
NLLanguage const NLLanguageHindi = @"hi";
NLLanguage const NLLanguageHungarian = @"hu";
NLLanguage const NLLanguageIcelandic = @"is";
NLLanguage const NLLanguageIndonesian = @"id";
NLLanguage const NLLanguageItalian = @"it";
NLLanguage const NLLanguageJapanese = @"ja";
NLLanguage const NLLanguageKannada = @"kn";
NLLanguage const NLLanguageKazakh = @"kk";
NLLanguage const NLLanguageKhmer = @"km";
NLLanguage const NLLanguageKorean = @"ko";
NLLanguage const NLLanguageLao = @"lo";
NLLanguage const NLLanguageMalay = @"ms";
NLLanguage const NLLanguageMalayalam = @"ml";
NLLanguage const NLLanguageMarathi = @"mr";
NLLanguage const NLLanguageMongolian = @"mn";
NLLanguage const NLLanguageNorwegian = @"nb";
NLLanguage const NLLanguageOriya = @"or";
NLLanguage const NLLanguagePersian = @"fa";
NLLanguage const NLLanguagePolish = @"pl";
NLLanguage const NLLanguagePortuguese = @"pt";
NLLanguage const NLLanguagePunjabi = @"pa";
NLLanguage const NLLanguageRomanian = @"ro";
NLLanguage const NLLanguageRussian = @"ru";
NLLanguage const NLLanguageSimplifiedChinese = @"zh-Hans";
NLLanguage const NLLanguageSinhalese = @"si";
NLLanguage const NLLanguageSlovak = @"sk";
NLLanguage const NLLanguageSpanish = @"es";
NLLanguage const NLLanguageSwedish = @"sv";
NLLanguage const NLLanguageTamil = @"ta";
NLLanguage const NLLanguageTelugu = @"te";
NLLanguage const NLLanguageThai = @"th";
NLLanguage const NLLanguageTibetan = @"bo";
NLLanguage const NLLanguageTraditionalChinese = @"zh-Hant";
NLLanguage const NLLanguageTurkish = @"tr";
NLLanguage const NLLanguageUkrainian = @"uk";
NLLanguage const NLLanguageUrdu = @"ur";
NLLanguage const NLLanguageVietnamese = @"vi";
NLLanguage const NLLanguageUndetermined = @"und";

// The documentation gives no string values; the scheme values follow Darling's own NSLinguisticTagScheme
// values for the corresponding schemes, and match what macOS 26.7.3 and 10.14.4 report (black-box
// observation). Test: tests/src/naturallanguage_placeholder.m
NLTagScheme const NLTagSchemeLexicalClass = @"LexicalClass";
NLTagScheme const NLTagSchemeNameTypeOrLexicalClass = @"NameTypeOrLexicalClass";
// NLTagSchemeLemma: public (NLTagScheme.h); the value is Darling's NSLinguisticTagSchemeLemma. Inference, not read from macOS.
NLTagScheme const NLTagSchemeLemma = @"Lemma";
// The two explicit metadata schemes use Foundation's corresponding public scheme names.
NLTagScheme const NLTagSchemeLanguage = @"Language";
NLTagScheme const NLTagSchemeScript = @"Script";

// The documentation gives no string values; the tag values follow Darling's own NSLinguisticTag values
// for the corresponding tags, and match what macOS 26.7.3 and 10.14.4 report (black-box observation).
// Test: tests/src/naturallanguage_placeholder.m
NLTag const NLTagNoun = @"Noun";
NLTag const NLTagVerb = @"Verb";
NLTag const NLTagAdjective = @"Adjective";
NLTag const NLTagNumber = @"Number";
NLTag const NLTagPersonalName = @"PersonalName";
NLTag const NLTagOrganizationName = @"OrganizationName";
NLTag const NLTagPlaceName = @"PlaceName";

// NLScript.h in the macOS SDK gives BCP-47 script tags "Latn" for Latin and "Cyrl" for Cyrillic
// verbatim in its header comment; other NLScript* constants are omitted until verified.
NLScript const NLScriptCyrillic = @"Cyrl";
NLScript const NLScriptLatin = @"Latn";
