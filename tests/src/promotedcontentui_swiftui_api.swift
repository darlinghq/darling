// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Darwin
import PromotedContentUI
import SwiftUI

var passed = 0
var failed = 0

func check(_ cond: Bool, _ msg: String) {
    if cond {
        passed += 1
    } else {
        failed += 1
        print("FAIL: \(msg)")
    }
}

@main
struct PromotedContentUISwiftUITest {
    static func main() {
        var env = EnvironmentValues()
        check(env.pinnedHeaderHeight == 0, "default pinnedHeaderHeight is 0")

        env.pinnedHeaderHeight = 44.5
        check(env.pinnedHeaderHeight == 44.5, "pinnedHeaderHeight stores 44.5")

        // Value semantics: mutating a copy does not mutate original
        var copy = env
        copy.pinnedHeaderHeight = 88.0
        check(env.pinnedHeaderHeight == 44.5, "original pinnedHeaderHeight unaffected by copy mutation")
        check(copy.pinnedHeaderHeight == 88.0, "copy pinnedHeaderHeight updated to 88.0")

        // Negative and zero round-trip cleanly
        env.pinnedHeaderHeight = -12.25
        check(env.pinnedHeaderHeight == -12.25, "negative CGFloat round-trips")
        env.pinnedHeaderHeight = 0
        check(env.pinnedHeaderHeight == 0, "zero round-trips")

        // KeyPath / property descriptor check
        let kp: WritableKeyPath<EnvironmentValues, CGFloat> = \.pinnedHeaderHeight
        env[keyPath: kp] = 64.0
        check(env[keyPath: kp] == 64.0, "writable key path read/write works")

        // Direct dlsym verification of all 3 target symbols on loaded PromotedContentUI image
        let targetSymbols = [
            "$s7SwiftUI17EnvironmentValuesV015PromotedContentB0E18pinnedHeaderHeight12CoreGraphics7CGFloatVvg",
            "$s7SwiftUI17EnvironmentValuesV015PromotedContentB0E18pinnedHeaderHeight12CoreGraphics7CGFloatVvpMV",
            "$s7SwiftUI17EnvironmentValuesV015PromotedContentB0E18pinnedHeaderHeight12CoreGraphics7CGFloatVvs",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), targetSymbols[0])
        var handle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            let isPromotedContentUI =
                path.hasSuffix("/PromotedContentUI.framework/Versions/A/PromotedContentUI") ||
                path.hasSuffix("/PromotedContentUI.framework/PromotedContentUI")
            check(isPromotedContentUI, "resolved image is PromotedContentUI (\(path))")
            if isPromotedContentUI {
                handle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY)
            }
        }
        check(handle != nil, "PromotedContentUI framework image loaded")
        if let h = handle {
            defer { dlclose(h) }
            for sym in targetSymbols {
                let symAddr = dlsym(h, sym)
                var symInfo = Dl_info()
                let owned = symAddr != nil && dladdr(symAddr, &symInfo) != 0 && symInfo.dli_fbase == info.dli_fbase
                check(owned, "symbol defined in PromotedContentUI: \(sym)")
            }
        }

        if failed == 0 {
            print("PASS: promotedcontentui_swiftui_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: promotedcontentui_swiftui_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
