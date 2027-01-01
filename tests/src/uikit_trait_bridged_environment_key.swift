// Copyright (C) 2026 Lubos Dolezel
//
// UITraitBridgedEnvironmentKey: an environment key of SwiftUI that reads and writes a UIKit trait. The expectations
// hold on macOS 26.7.3 (Mac Catalyst). No display needed.
//
// Build it as a Mac Catalyst program (-target <arch>-apple-ios26.0-macabi): otherwise dyld does not find the UIKit of
// iOSSupport. Against a configured build tree: swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch>, -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit) and
// @<build>/src/external/swift/openswiftui-test-flags.rsp (SwiftUI), linked with -framework UIKit -framework SwiftUI.

import SwiftUI
import UIKit
#if canImport(UIKitSwiftUI)
import UIKitSwiftUI // Darling declares the protocol in a module of its own.
#endif

var failures = 0

func check(_ condition: Bool, _ what: String) {
    if !condition {
        print("FAIL \(what)")
        failures += 1
    }
}

struct Trait: UITraitDefinition {
    static let defaultValue = "none"
}

struct Key: EnvironmentKey {
    static let defaultValue = "none"
}

extension Key: UITraitBridgedEnvironmentKey {
    static func read(from traitCollection: UITraitCollection) -> String {
        return traitCollection[Trait.self]
    }

    static func write(to mutableTraits: inout any UIMutableTraits, value: String) {
        mutableTraits[Trait.self] = value
    }
}

struct Plain: EnvironmentKey {
    static let defaultValue = 0
}

// Through the protocol, as SwiftUI does.
func roundTrip<K: UITraitBridgedEnvironmentKey>(_ key: K.Type, _ value: K.Value) -> (K.Value, K.Value) {
    let traits = UITraitCollection { K.write(to: &$0, value: value) }
    return (K.read(from: traits), K.read(from: UITraitCollection()))
}

let (set, unset) = roundTrip(Key.self, "value")
check(set == "value" && unset == "none", "round trip")

let types: [Any.Type] = [Key.self, Plain.self]
check(types.map { $0 is any EnvironmentKey.Type } == [true, true], "environment keys")
check(types.map { $0 is any UITraitBridgedEnvironmentKey.Type } == [true, false], "bridged keys")

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
