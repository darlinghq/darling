// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import SwiftUI
import AccessibilitySettingsUI
import AccessibilitySettingsUIShims
import Darwin

private var passed = 0
private var failed = 0

private func check(_ condition: Bool, _ name: String) {
    if condition {
        passed += 1
    } else {
        failed += 1
        print("FAIL: \(name)")
    }
}

private func isView<V: View>(_: V) -> Bool {
    true
}

@main
struct AccessibilitySettingsUIAPITest {
    static func main() {
        let defaultView = AXSUIVoiceOverSpeechView()
        check(defaultView.overrideSettings == nil, "default init overrideSettings is nil")
        check(isView(defaultView) && isView(defaultView.body), "defaultView and body conform to View")

        let explicitNilView = AXSUIVoiceOverSpeechView(overrideSettings: nil)
        check(explicitNilView.overrideSettings == nil, "explicit nil init overrideSettings is nil")
        check(isView(explicitNilView) && isView(explicitNilView.body), "explicitNilView and body conform to View")

        var builderCalls = 0
        let defaultBuilderView = AXSUIVoiceOverSpeechView {
            builderCalls += 1
            return Text("Default Builder")
        }
        check(defaultBuilderView.overrideSettings == nil && builderCalls == 1, "default @ViewBuilder init executes once")
        check(isView(defaultBuilderView) && isView(defaultBuilderView.body), "defaultBuilderView and body conform to View")

        let nilBuilderView = AXSUIVoiceOverSpeechView(overrideSettings: nil) {
            builderCalls += 1
            return Text("Nil Builder")
        }
        check(nilBuilderView.overrideSettings == nil && builderCalls == 2, "nil @ViewBuilder init executes once")
        check(isView(nilBuilderView) && isView(nilBuilderView.body), "nilBuilderView and body conform to View")

        // ARC lifetime/refcount test for unsafeBitCast-backed overrideSettings storage
        weak var weakSettings: AXSettings?
        autoreleasepool {
            var view: AXSUIVoiceOverSpeechView<EmptyView>?
            autoreleasepool {
                let created = AXSettings()
                weakSettings = created
                view = AXSUIVoiceOverSpeechView(overrideSettings: created)
                check(view?.overrideSettings === created, "overrideSettings identity preserved")
            }
            check(weakSettings != nil, "view retains AXSettings after caller drops ref")
            let read1 = view?.overrideSettings
            let read2 = view?.overrideSettings
            check(read1 != nil && read1 === read2 && read1 === weakSettings, "repeated overrideSettings reads preserve identity")
            if let v = view {
                check(isView(v) && isView(v.body), "scoped view and body conform to View")
            }
            view = nil
        }
        check(weakSettings == nil, "AXSettings deallocates once view is released (no retain leak)")

        // Custom content with non-nil overrideSettings
        autoreleasepool {
            let settings = AXSettings()
            let customView = AXSUIVoiceOverSpeechView(overrideSettings: settings) {
                builderCalls += 1
                return Text("Rate")
            }
            check(customView.overrideSettings === settings && builderCalls == 3, "custom content overrideSettings preserved")
            check(isView(customView) && isView(customView.body), "customView and body conform to View")
        }

        // Verify runtime symbol ownership for both required symbols and hidden placeholder
        let requiredSymbols = [
            "$s23AccessibilitySettingsUI24AXSUIVoiceOverSpeechViewV08overrideB0ACy05SwiftC005EmptyG0VGSo10AXSettingsCSg_tcAGRszrlufC",
            "$s23AccessibilitySettingsUI24AXSUIVoiceOverSpeechViewVMn",
        ]
        for symName in requiredSymbols {
            if let sym = dlsym(UnsafeMutableRawPointer(bitPattern: -2), symName) {
                var info = Dl_info()
                let ok = dladdr(sym, &info) != 0
                let path = info.dli_fname.map { String(cString: $0) } ?? ""
                check(ok && path.contains("AccessibilitySettingsUI.framework/Versions/A/AccessibilitySettingsUI"), "dladdr owns \(symName)")
            } else {
                check(false, "dlsym found \(symName)")
            }
        }

        let leaked = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "__darling_accessibilitysettingsui_placeholder")
        check(leaked == nil, "C placeholder symbol is hidden")

        if failed == 0 {
            print("PASS: accessibilitysettingsui_api (\(passed)/\(passed + failed) checks)")
        } else {
            print("FAIL: accessibilitysettingsui_api (\(passed)/\(passed + failed) checks, \(failed) failed)")
        }
        Darwin.exit(failed == 0 ? 0 : 1)
    }
}
