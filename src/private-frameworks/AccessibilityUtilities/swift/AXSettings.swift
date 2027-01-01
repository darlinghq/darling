// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AccessibilityUtilitiesShims
import Foundation

@objc @implementation extension AXSettings {
    @nonobjc private static let _shared = AXSettings()

    @objc public class func sharedInstance() -> AXSettings {
        return _shared
    }

    @nonobjc public final let voiceover: VoiceOver = VoiceOver()

    @objc override init() {
        super.init()
    }
}

extension AXSettings {
    public static var shared: AXSettings {
        return _shared
    }

    public final class VoiceOver {
        private let lock = NSLock()
        private let defaults: UserDefaults

        public init(defaults: UserDefaults = UserDefaults(suiteName: "com.apple.Accessibility") ?? .standard) {
            self.defaults = defaults
        }

        private func readBool(_ key: String) -> Bool {
            lock.lock()
            defer { lock.unlock() }
            return defaults.bool(forKey: key)
        }

        private func writeBool(_ value: Bool, forKey key: String) {
            lock.lock()
            defer { lock.unlock() }
            defaults.set(value, forKey: key)
        }

        private func readInt(_ key: String) -> Int {
            lock.lock()
            defer { lock.unlock() }
            return defaults.integer(forKey: key)
        }

        private func writeInt(_ value: Int, forKey key: String) {
            lock.lock()
            defer { lock.unlock() }
            defaults.set(value, forKey: key)
        }

        public var brailleUIVisualsEnabled: Bool {
            get { readBool("VoiceOverBrailleUIVisualsEnabled") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUIVisualsEnabled") }
        }

        public var brailleUIShowsBackButton: Bool {
            get { readBool("VoiceOverBrailleUIShowsBackButton") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUIShowsBackButton") }
        }

        public var brailleUIBRFReflowEnabled: Bool {
            get { readBool("VoiceOverBrailleUIBRFReflowEnabled") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUIBRFReflowEnabled") }
        }

        public var brailleUILiveCaptionsSource: AXSVoiceOverBrailleUILiveCaptionsSource {
            get { AXSVoiceOverBrailleUILiveCaptionsSource(rawValue: readInt("VoiceOverBrailleUILiveCaptionsSource")) }
            set { writeInt(newValue.rawValue, forKey: "VoiceOverBrailleUILiveCaptionsSource") }
        }

        public var brailleUIBrailleNotesSortType: AXSVoiceOverBrailleUIBrailleNotesSortType {
            get { AXSVoiceOverBrailleUIBrailleNotesSortType(rawValue: readInt("VoiceOverBrailleUIBrailleNotesSortType")) }
            set { writeInt(newValue.rawValue, forKey: "VoiceOverBrailleUIBrailleNotesSortType") }
        }

        public var brailleUIReadListItemsEnabled: Bool {
            get { readBool("VoiceOverBrailleUIReadListItemsEnabled") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUIReadListItemsEnabled") }
        }

        public var brailleUICalculatorUsesUEBMath: Bool {
            get { readBool("VoiceOverBrailleUICalculatorUsesUEBMath") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUICalculatorUsesUEBMath") }
        }

        public var brailleUIBrailleNotesSortDirection: AXSVoiceOverBrailleUIBrailleNotesSortDirection {
            get { AXSVoiceOverBrailleUIBrailleNotesSortDirection(rawValue: readInt("VoiceOverBrailleUIBrailleNotesSortDirection")) }
            set { writeInt(newValue.rawValue, forKey: "VoiceOverBrailleUIBrailleNotesSortDirection") }
        }

        public var brailleUITypingSpeechFeedbackEnabled: Bool {
            get { readBool("VoiceOverBrailleUITypingSpeechFeedbackEnabled") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUITypingSpeechFeedbackEnabled") }
        }

        public var brailleUIShouldReopenViewsWhenRestart: Bool {
            get { readBool("VoiceOverBrailleUIShouldReopenViewsWhenRestart") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUIShouldReopenViewsWhenRestart") }
        }

        public var brailleUIBRFStripPageIndicatorsEnabled: Bool {
            get { readBool("VoiceOverBrailleUIBRFStripPageIndicatorsEnabled") }
            set { writeBool(newValue, forKey: "VoiceOverBrailleUIBRFStripPageIndicatorsEnabled") }
        }
    }
}
