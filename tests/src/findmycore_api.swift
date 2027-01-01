// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import FeatureFlags
import FindMyBase
import FindMyCore
import Foundation

private var passed = 0
private var failures = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

@main
struct FindMyCoreAPITest {
	static func main() {
		// 1. FindMyBase.Feature.FindMyUI + FeatureFlagsKey.isEnabled()
		let pickerFlag = FindMyBase.Feature.FindMyUI.newContactPicker
		let rowsFlag = FindMyBase.Feature.FindMyUI.newPeopleListRows
		check(pickerFlag != rowsFlag, "FindMyUI enum cases are distinct")
		check(pickerFlag.isEnabled() == FeatureFlags.isFeatureEnabled(pickerFlag), "FeatureFlagsKey.isEnabled matches FeatureFlags")

		// 2. FindMyRelativeDate + RecencyKey (same/different date, now vs live, duration diffs)
		let nowKey = FindMyRelativeDate.RecencyKey.now(
			recencyDuration: PublishedLocation.Constants.regularLocationRecencyDuration,
			isNewDuration: PublishedLocation.Constants.generalTimestampIsNewThreshold,
			isOldDuration: PublishedLocation.Constants.generalTimestampIsOldThreshold
		)
		let nowKeyDiffDur = FindMyRelativeDate.RecencyKey.now(
			recencyDuration: .seconds(120),
			isNewDuration: PublishedLocation.Constants.generalTimestampIsNewThreshold,
			isOldDuration: PublishedLocation.Constants.generalTimestampIsOldThreshold
		)
		let liveKey = FindMyRelativeDate.RecencyKey.live(
			recencyDuration: PublishedLocation.Constants.liveLocationRecencyDuration,
			isNewDuration: PublishedLocation.Constants.generalTimestampIsNewThreshold,
			isOldDuration: PublishedLocation.Constants.generalTimestampIsOldThreshold
		)
		let t0 = Date(timeIntervalSince1970: 1_700_000_000)
		let t1 = Date(timeIntervalSince1970: 1_700_000_060)
		let rd1 = FindMyRelativeDate(date: t0, recencyKey: nowKey)
		let rd2 = FindMyRelativeDate(date: t0, recencyKey: nowKey)
		let rdDiffDate = FindMyRelativeDate(date: t1, recencyKey: nowKey)
		let rdDiffDur = FindMyRelativeDate(date: t0, recencyKey: nowKeyDiffDur)
		let rdLive = FindMyRelativeDate(date: t0, recencyKey: liveKey)
		check(rd1 == rd2 && rd1.hashValue == rd2.hashValue, "FindMyRelativeDate Equatable + Hashable")
		check(rd1 != rdDiffDate && rd1 != rdDiffDur && rd1 != rdLive, "FindMyRelativeDate distinguishes date, duration, and live")

		// 3. FindMyUserDefaults + Bool: FindMyUserDefaultsValue + internalBuildOnly gating (no .standard fallback)
		let suiteName = "org.darlinghq.findmycore.test.\(UUID().uuidString)"
		if let suite = UserDefaults(suiteName: suiteName) {
			defer { suite.removePersistentDomain(forName: suiteName) }
			let defaults = FindMyUserDefaults(userDefaults: suite)
			let publicKey = FindMyUserDefaults.Key<Bool>(rawValue: "testFlag", internalBuildOnly: false)
			let internalKey = FindMyUserDefaults.Key<Bool>(rawValue: "internalFlag", internalBuildOnly: true)
			check(defaults.value(for: publicKey) == false, "Unset Bool key returns false")
			defaults.setValue(true, for: publicKey)
			defaults.setValue(true, for: internalKey)
			check(defaults.value(for: publicKey) == true, "Stored Bool key reads back true")
			check(defaults.value(for: internalKey) == false, "internalBuildOnly key returns default on non-internal build")
		} else {
			check(false, "UserDefaults(suiteName:) succeeded")
		}
		_ = FindMyUserDefaults.standard

		// 4. FindMyLocalizationTable + String.nilIfEmpty + String.fmLocalized edge cases
		check("".nilIfEmpty == nil && "hello".nilIfEmpty == "hello", "String.nilIfEmpty")
		let tableNilBundle = FindMyLocalizationTable(tableName: "Localizable", tableBundle: nil)
		let tableMainBundle = FindMyLocalizationTable(tableName: "Localizable", tableBundle: .main)
		check("50% done".fmLocalized(replacements: nil, table: nil) == "50% done", "fmLocalized preserves % with nil replacements")
		check("Hello %@".fmLocalized(replacements: [], table: tableNilBundle) == "Hello %@", "fmLocalized preserves % with empty replacements")
		check("Count: %d (%@)".fmLocalized(replacements: [3, "items"], table: tableMainBundle) == "Count: 3 (items)", "fmLocalized with replacements")

		// 5. PersonModel.Handle + Kind edge cases + Comparable/Hashable/Equatable
		let emailA = PersonModel.Handle(rawValue: "Alice@Example.com")
		let emailALower = PersonModel.Handle(rawValue: "alice@example.com")
		let emailTrim = PersonModel.Handle(rawValue: "  bob@example.org  ")
		let phone = PersonModel.Handle(rawValue: "+1 (408) 555-0199")
		let phone3 = PersonModel.Handle(rawValue: "123")
		check(emailA.kind == .email && emailTrim.kind == .email, "Handle detects valid emails incl. trimmed")
		check(phone.kind == .phoneNumber && phone3.kind == .phoneNumber, "Handle detects valid phone numbers")
		for invalid in ["", "   ", "a@b", "@b.com", "a@.com", "a@b.", "a b@c.com", "a@b..c", "12", "123abc", "not-a-handle"] {
			check(PersonModel.Handle(rawValue: invalid).kind == .unknown, "Handle rejects invalid '\(invalid)' as .unknown")
		}
		check(emailA == emailALower && emailA.hashValue == emailALower.hashValue, "Handle equality/hash case-insensitive")
		check(!(emailA < emailALower) && !(emailALower < emailA) && phone < emailA, "Handle Comparable antisymmetry and ordering")
		check(emailA.rawValue == "Alice@Example.com" && emailA.label == "Alice@Example.com" && emailA.debugDescription == "Alice@Example.com",
			"Handle rawValue/label/debugDescription")

		// 6. PublishedLocation.Label (all lengths, compact vs detailed, dedup, customLabel, medium-only)
		check(!PublishedLocation.Label.noLocationLabel.isEmpty, "noLocationLabel non-empty")
		let label = PublishedLocation.Label(
			customLabel: nil, coarseLabel: "Cupertino", streetLabel: "1 Infinite Loop",
			smallLabel: "Apple Park", mediumLabel: "Cupertino, CA",
			largeLabel: "Cupertino, CA, USA", poiLabel: "Visitor Center"
		)
		check(label.combinedNoFallbackLabel(maxLength: .coarse) == "Cupertino", "combined(.coarse)")
		check(label.combinedNoFallbackLabel(maxLength: .small) == "Apple Park", "combined(.small)")
		check(label.combinedNoFallbackLabel(maxLength: .medium) == "Cupertino, CA", "combined(.medium)")
		check(label.combinedNoFallbackLabel(maxLength: .large) == "Cupertino, CA, USA", "combined(.large)")
		let detailed = label.primaryAndSecondaryNoFallbackLabel(isInaccurate: false, detailLevel: .detailed)
		check(detailed.primary == "Visitor Center" && detailed.secondary == "Cupertino, CA", "primaryAndSecondary detailed")
		let compact = label.primaryAndSecondaryNoFallbackLabel(isInaccurate: false, detailLevel: .compact)
		check(compact.primary == "Visitor Center" && compact.secondary == nil, "primaryAndSecondary compact")
		let inaccurate = label.primaryAndSecondaryNoFallbackLabel(isInaccurate: true, detailLevel: .detailed)
		check(inaccurate.primary == "Cupertino" && inaccurate.secondary == nil, "primaryAndSecondary inaccurate")

		let customDedup = PublishedLocation.Label(
			customLabel: "Home", coarseLabel: "Town", streetLabel: nil,
			smallLabel: nil, mediumLabel: "Home", largeLabel: "Town, State", poiLabel: nil
		)
		let dedupRes = customDedup.primaryAndSecondaryNoFallbackLabel(isInaccurate: false, detailLevel: .detailed)
		check(customDedup.combinedNoFallbackLabel(maxLength: .large) == "Home", "customLabel precedence")
		check(dedupRes.primary == "Home" && dedupRes.secondary == "Town, State", "secondary skips duplicate of primary")

		let mediumOnly = PublishedLocation.Label(
			customLabel: nil, coarseLabel: nil, streetLabel: nil,
			smallLabel: nil, mediumLabel: "Bay Area", largeLabel: nil, poiLabel: nil
		)
		let medRes = mediumOnly.primaryAndSecondaryNoFallbackLabel(isInaccurate: false, detailLevel: .detailed)
		check(medRes.primary == "Bay Area" && medRes.secondary == nil, "medium-only label falls back into primary")

		let emptyLabel = PublishedLocation.Label(
			customLabel: "", coarseLabel: nil, streetLabel: nil,
			smallLabel: nil, mediumLabel: nil, largeLabel: nil, poiLabel: nil
		)
		check(emptyLabel.combinedNoFallbackLabel(maxLength: .small) == nil, "empty label returns nil")

		// 7. Symbol + Color
		let presets: [FindMyCore.Symbol] = [
			.questionMark, .info, .mute, .favorite, .settings, .satellite, .temporary
		]
		check(Set(presets).count == 7 && FindMyCore.Symbol.info.color == .gray, "All 7 Symbol presets distinct with .gray color")

		// 8. Verify all 69 exported target symbols directly on FindMyCore image via dlsym
		let fwPath = "/System/Library/PrivateFrameworks/FindMyCore.framework/Versions/A/FindMyCore"
		let handle = dlopen(fwPath, RTLD_NOW)
		check(handle != nil, "dlopen(FindMyCore) succeeded")
		if let handle {
			let requiredSymbols = [
				"$s10FindMyBase7FeatureO0aB4CoreE0aB2UIO0D5Flags0dG3KeyADMc",
				"$s10FindMyBase7FeatureO0aB4CoreE0aB2UIO16newContactPickeryA2FmFWC",
				"$s10FindMyBase7FeatureO0aB4CoreE0aB2UIO17newPeopleListRowsyA2FmFWC",
				"$s10FindMyBase7FeatureO0aB4CoreE0aB2UIOMa",
				"$s10FindMyCore0aB12RelativeDateV10RecencyKeyV3now15recencyDuration05isNewJ00k3OldJ0AEs0J0V_A2KtFZ",
				"$s10FindMyCore0aB12RelativeDateV10RecencyKeyV4live15recencyDuration05isNewJ00k3OldJ0AEs0J0V_A2KtFZ",
				"$s10FindMyCore0aB12RelativeDateV10RecencyKeyVMa",
				"$s10FindMyCore0aB12RelativeDateV10RecencyKeyVMn",
				"$s10FindMyCore0aB12RelativeDateV2eeoiySbAC_ACtFZ",
				"$s10FindMyCore0aB12RelativeDateV4date10recencyKeyAC10Foundation0E0V_AC07RecencyH0VtcfC",
				"$s10FindMyCore0aB12RelativeDateVMa",
				"$s10FindMyCore0aB12RelativeDateVMn",
				"$s10FindMyCore0aB12RelativeDateVSHAAMc",
				"$s10FindMyCore0aB12UserDefaultsV3KeyV8rawValue17internalBuildOnlyAEy_xGSS_SbtcfC",
				"$s10FindMyCore0aB12UserDefaultsV3KeyVMn",
				"$s10FindMyCore0aB12UserDefaultsV5value3forxAC3KeyVy_xG_tAA0abdE5ValueRzlF",
				"$s10FindMyCore0aB12UserDefaultsV8standardACvgZ",
				"$s10FindMyCore0aB12UserDefaultsVMa",
				"$s10FindMyCore0aB17LocalizationTableV9tableName0F6BundleACSS_So8NSBundleCSgtcfC",
				"$s10FindMyCore0aB17LocalizationTableVMa",
				"$s10FindMyCore0aB17LocalizationTableVMn",
				"$s10FindMyCore11PersonModelV6HandleV16debugDescriptionSSvg",
				"$s10FindMyCore11PersonModelV6HandleV2eeoiySbAE_AEtFZ",
				"$s10FindMyCore11PersonModelV6HandleV4KindO11phoneNumberyA2GmFWC",
				"$s10FindMyCore11PersonModelV6HandleV4KindO5emailyA2GmFWC",
				"$s10FindMyCore11PersonModelV6HandleV4KindO7unknownyA2GmFWC",
				"$s10FindMyCore11PersonModelV6HandleV4KindOMa",
				"$s10FindMyCore11PersonModelV6HandleV4KindOMn",
				"$s10FindMyCore11PersonModelV6HandleV4KindOSQAAMc",
				"$s10FindMyCore11PersonModelV6HandleV4kindAE4KindOvg",
				"$s10FindMyCore11PersonModelV6HandleV5labelSSvg",
				"$s10FindMyCore11PersonModelV6HandleV8rawValueAESS_tcfC",
				"$s10FindMyCore11PersonModelV6HandleV8rawValueSSvg",
				"$s10FindMyCore11PersonModelV6HandleVMa",
				"$s10FindMyCore11PersonModelV6HandleVMn",
				"$s10FindMyCore11PersonModelV6HandleVSHAAMc",
				"$s10FindMyCore11PersonModelV6HandleVSLAAMc",
				"$s10FindMyCore11PersonModelV6HandleVSQAAMc",
				"$s10FindMyCore17PublishedLocationV5LabelV018combinedNoFallbackF09maxLengthSSSgAE0K0O_tF",
				"$s10FindMyCore17PublishedLocationV5LabelV029primaryAndSecondaryNoFallbackF012isInaccurate11detailLevelSSSg0G0_AI9secondarytSb_AE06DetailO0OtF",
				"$s10FindMyCore17PublishedLocationV5LabelV02noeF0SSvgZ",
				"$s10FindMyCore17PublishedLocationV5LabelV06customF006coarseF006streetF005smallF006mediumF005largeF003poiF0AESSSg_A6MtcfC",
				"$s10FindMyCore17PublishedLocationV5LabelV11DetailLevelO8detailedyA2GmFWC",
				"$s10FindMyCore17PublishedLocationV5LabelV11DetailLevelOMa",
				"$s10FindMyCore17PublishedLocationV5LabelV6LengthO5smallyA2GmFWC",
				"$s10FindMyCore17PublishedLocationV5LabelV6LengthO6coarseyA2GmFWC",
				"$s10FindMyCore17PublishedLocationV5LabelV6LengthOMa",
				"$s10FindMyCore17PublishedLocationV5LabelVMa",
				"$s10FindMyCore17PublishedLocationV9ConstantsO04liveE15RecencyDurations0I0VvgZ",
				"$s10FindMyCore17PublishedLocationV9ConstantsO07regularE15RecencyDurations0I0VvgZ",
				"$s10FindMyCore17PublishedLocationV9ConstantsO30generalTimestampIsNewThresholds8DurationVvgZ",
				"$s10FindMyCore17PublishedLocationV9ConstantsO30generalTimestampIsOldThresholds8DurationVvgZ",
				"$s10FindMyCore6SymbolV12questionMarkACvgZ",
				"$s10FindMyCore6SymbolV4infoACvgZ",
				"$s10FindMyCore6SymbolV4muteACvgZ",
				"$s10FindMyCore6SymbolV5ColorO4grayyA2EmFWC",
				"$s10FindMyCore6SymbolV5ColorOMa",
				"$s10FindMyCore6SymbolV8favoriteACvgZ",
				"$s10FindMyCore6SymbolV8settingsACvgZ",
				"$s10FindMyCore6SymbolV9satelliteACvgZ",
				"$s10FindMyCore6SymbolV9temporaryACvgZ",
				"$s10FindMyCore6SymbolVMa",
				"$s10FindMyCore6SymbolVMn",
				"$s10FindMyCore6SymbolVSHAAMc",
				"$s10FindMyCore6SymbolVSQAAMc",
				"$s12FeatureFlags0aB3KeyP10FindMyCoreE9isEnabledSbyF",
				"$sSS10FindMyCoreE10nilIfEmptySSSgvg",
				"$sSS10FindMyCoreE11fmLocalized12replacements5tableSSSays7CVarArg_pGSg_AA0aB17LocalizationTableVSgtF",
				"$sSb10FindMyCore0aB17UserDefaultsValueAAWP",
			]
			for sym in requiredSymbols {
				check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
			}
			dlclose(handle)
		}

		if failures == 0 {
			print("PASS: findmycore_api (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: findmycore_api (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}
}
