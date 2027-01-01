// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AccessibilityUtilities
import AccessibilityUtilitiesShims
import Darwin
import Foundation

private var passed = 0
private var failed = 0

private func check(_ condition: Bool, _ label: String) {
    if condition {
        passed += 1
    } else {
        failed += 1
        print("FAIL: \(label)")
    }
}

private final class SubAXSettings: AXSettings {}

@main
struct AccessibilityUtilitiesAPITest {
    static func main() {
        // 1. AXDurationStringForDurationWithSeconds (including boundary and rounding edge cases)
        check(AXDurationStringForDurationWithSeconds(0) == "0 seconds", "duration 0")
        check(AXDurationStringForDurationWithSeconds(-0.0) == "0 seconds", "duration -0.0")
        check(AXDurationStringForDurationWithSeconds(-0.6) == "0 seconds", "duration -0.6")
        check(AXDurationStringForDurationWithSeconds(-5) == "0 seconds", "duration negative")
        check(AXDurationStringForDurationWithSeconds(.nan) == "0 seconds", "duration NaN")
        check(AXDurationStringForDurationWithSeconds(.infinity) == "0 seconds", "duration +inf")
        check(AXDurationStringForDurationWithSeconds(-.infinity) == "0 seconds", "duration -inf")
        check(AXDurationStringForDurationWithSeconds(0.4) == "0 seconds", "duration 0.4")
        check(AXDurationStringForDurationWithSeconds(nextafter(0.5, 0.0)) == "0 seconds", "duration nextafter(0.5, 0)")
        check(AXDurationStringForDurationWithSeconds(0.5) == "1 second", "duration 0.5")
        check(AXDurationStringForDurationWithSeconds(1) == "1 second", "duration 1s")
        check(AXDurationStringForDurationWithSeconds(45) == "45 seconds", "duration 45s")
        check(AXDurationStringForDurationWithSeconds(60) == "1 minute", "duration 60s")
        check(AXDurationStringForDurationWithSeconds(61) == "1 minute, 1 second", "duration 61s")
        check(AXDurationStringForDurationWithSeconds(3600) == "1 hour", "duration 3600s")
        check(AXDurationStringForDurationWithSeconds(3660) == "1 hour, 1 minute", "duration 3660s")
        check(AXDurationStringForDurationWithSeconds(3665) == "1 hour, 1 minute, 5 seconds", "duration 3665s")
        check(AXDurationStringForDurationWithSeconds(7200) == "2 hours", "duration 7200s")
        let maxStr = AXDurationStringForDurationWithSeconds(Double.greatestFiniteMagnitude)
        let int64MaxStr = AXDurationStringForDurationWithSeconds(Double(Int64.max))
        check(!maxStr.contains("-") && maxStr.contains("hours") && maxStr == int64MaxStr, "duration clamps large doubles to LLONG_MAX without negative overflow")

        // 2. AXSettings singleton, direct init, subclass sharedInstance, and stored voiceover property
        let shared1 = AXSettings.shared
        let shared2 = AXSettings.sharedInstance()
        let subShared = SubAXSettings.sharedInstance()
        let direct = AXSettings()
        check(shared1 === shared2, "AXSettings.shared === AXSettings.sharedInstance()")
        check(subShared === shared1, "SubAXSettings.sharedInstance() returns shared AXSettings safely")
        check(direct !== shared1 && direct.voiceover !== shared1.voiceover, "AXSettings() creates distinct instance and voiceover")
        check(shared1.voiceover === shared2.voiceover, "AXSettings.voiceover stable instance")

        // 3. Isolated UserDefaults-backed VoiceOver Braille UI properties
        let suiteName = "org.darlinghq.test.accessibilityutilities.\(getpid())"
        let defaults = UserDefaults(suiteName: suiteName)!

        do {
            defer { defaults.removePersistentDomain(forName: suiteName) }

            let vo = AXSettings.VoiceOver(defaults: defaults)
            // Initial defaults
            check(!vo.brailleUIVisualsEnabled, "brailleUIVisualsEnabled default false")
            check(!vo.brailleUIShowsBackButton, "brailleUIShowsBackButton default false")
            check(!vo.brailleUIBRFReflowEnabled, "brailleUIBRFReflowEnabled default false")
            check(vo.brailleUILiveCaptionsSource == AXSVoiceOverBrailleUILiveCaptionsSourceMicrophone, "brailleUILiveCaptionsSource default 0")
            check(vo.brailleUIBrailleNotesSortType == AXSVoiceOverBrailleUIBrailleNotesSortTypeDateModified, "brailleUIBrailleNotesSortType default 0")
            check(!vo.brailleUIReadListItemsEnabled, "brailleUIReadListItemsEnabled default false")
            check(!vo.brailleUICalculatorUsesUEBMath, "brailleUICalculatorUsesUEBMath default false")
            check(vo.brailleUIBrailleNotesSortDirection == AXSVoiceOverBrailleUIBrailleNotesSortDirectionDescending, "brailleUIBrailleNotesSortDirection default 0")
            check(!vo.brailleUITypingSpeechFeedbackEnabled, "brailleUITypingSpeechFeedbackEnabled default false")
            check(!vo.brailleUIShouldReopenViewsWhenRestart, "brailleUIShouldReopenViewsWhenRestart default false")
            check(!vo.brailleUIBRFStripPageIndicatorsEnabled, "brailleUIBRFStripPageIndicatorsEnabled default false")

            // Round-trip all 11 properties
            vo.brailleUIVisualsEnabled = true
            vo.brailleUIShowsBackButton = true
            vo.brailleUIBRFReflowEnabled = true
            vo.brailleUILiveCaptionsSource = AXSVoiceOverBrailleUILiveCaptionsSourceSystemAudio
            vo.brailleUIBrailleNotesSortType = AXSVoiceOverBrailleUIBrailleNotesSortTypeTitle
            vo.brailleUIReadListItemsEnabled = true
            vo.brailleUICalculatorUsesUEBMath = true
            vo.brailleUIBrailleNotesSortDirection = AXSVoiceOverBrailleUIBrailleNotesSortDirectionAscending
            vo.brailleUITypingSpeechFeedbackEnabled = true
            vo.brailleUIShouldReopenViewsWhenRestart = true
            vo.brailleUIBRFStripPageIndicatorsEnabled = true

            // Persistence across a second VoiceOver reader on the same suite for all 11 properties
            let vo2 = AXSettings.VoiceOver(defaults: defaults)
            check(vo2.brailleUIVisualsEnabled, "vo2 brailleUIVisualsEnabled persisted")
            check(vo2.brailleUIShowsBackButton, "vo2 brailleUIShowsBackButton persisted")
            check(vo2.brailleUIBRFReflowEnabled, "vo2 brailleUIBRFReflowEnabled persisted")
            check(vo2.brailleUILiveCaptionsSource == AXSVoiceOverBrailleUILiveCaptionsSourceSystemAudio, "vo2 brailleUILiveCaptionsSource persisted")
            check(vo2.brailleUIBrailleNotesSortType == AXSVoiceOverBrailleUIBrailleNotesSortTypeTitle, "vo2 brailleUIBrailleNotesSortType persisted")
            check(vo2.brailleUIReadListItemsEnabled, "vo2 brailleUIReadListItemsEnabled persisted")
            check(vo2.brailleUICalculatorUsesUEBMath, "vo2 brailleUICalculatorUsesUEBMath persisted")
            check(vo2.brailleUIBrailleNotesSortDirection == AXSVoiceOverBrailleUIBrailleNotesSortDirectionAscending, "vo2 brailleUIBrailleNotesSortDirection persisted")
            check(vo2.brailleUITypingSpeechFeedbackEnabled, "vo2 brailleUITypingSpeechFeedbackEnabled persisted")
            check(vo2.brailleUIShouldReopenViewsWhenRestart, "vo2 brailleUIShouldReopenViewsWhenRestart persisted")
            check(vo2.brailleUIBRFStripPageIndicatorsEnabled, "vo2 brailleUIBRFStripPageIndicatorsEnabled persisted")

            // Reset back to false / defaults and verify KeyPath (vpMV) writes
            let kp: ReferenceWritableKeyPath<AXSettings.VoiceOver, Bool> = \.brailleUIVisualsEnabled
            vo[keyPath: kp] = false
            check(!vo2.brailleUIVisualsEnabled, "VoiceOver KeyPath reset to false")
            let kpEnum: ReferenceWritableKeyPath<AXSettings.VoiceOver, AXSVoiceOverBrailleUILiveCaptionsSource> = \.brailleUILiveCaptionsSource
            vo[keyPath: kpEnum] = AXSVoiceOverBrailleUILiveCaptionsSourceMicrophone
            check(vo2.brailleUILiveCaptionsSource == AXSVoiceOverBrailleUILiveCaptionsSourceMicrophone, "VoiceOver enum KeyPath reset")
            vo.brailleUIBRFStripPageIndicatorsEnabled = false
            check(!vo2.brailleUIBRFStripPageIndicatorsEnabled, "VoiceOver bool reset persisted")
        }

        if failed == 0 {
            print("PASS: AccessibilityUtilities Wave 1 (\(passed) checks)")
            exit(0)
        } else {
            print("FAILED: \(failed) of \(passed + failed) checks")
            exit(1)
        }
    }
}
