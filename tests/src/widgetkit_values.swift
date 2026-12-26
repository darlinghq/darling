// The WidgetKit values and calls that applications import besides WidgetCenter: the raw values of WidgetFamily, the
// rendering modes, the ControlCenter reload requests and the C names of the user info keys.
// Uses only API of the macOS SDK, so that it also builds on a Mac (macOS 26, no controls installed):
//   swiftc widgetkit_values.swift
// and for Mac Catalyst with -target <arch>-apple-ios26.0-macabi and the iOSSupport search paths. Darling's build has only
// macOS modules: it defines TEST_AS_CATALYST for the program that dyld runs as a Mac Catalyst process (CMakeLists.txt).

import Darwin
import WidgetKit

var failures = 0

func check(_ condition: Bool, _ message: String) {
    if !condition {
        print("FAIL: \(message)")
        failures += 1
    }
}

#if targetEnvironment(macCatalyst) || TEST_AS_CATALYST
let accessories = [6: "accessoryCircular", 7: "accessoryRectangular", 8: "accessoryInline"]
#else
let accessories: [Int: String] = [:]
#endif
let families = [0: "systemSmall", 1: "systemMedium", 2: "systemLarge", 3: "systemExtraLarge", 4: "systemExtraLargePortrait"]
    .merging(accessories) { first, _ in first }
for raw in -1...16 {
    let family = WidgetFamily(rawValue: raw)
    check(family.map { "\($0)" } == families[raw], "family \(raw) is \(String(describing: family))")
    check(family == nil || family?.rawValue == raw, "family \(raw) has another raw value")
}

let modes: [WidgetRenderingMode] = [.fullColor, .accented, .vibrant]
check(modes.map { "\($0)" } == ["fullColor", "accented", "vibrant"], "the descriptions of the modes are \(modes)")
for (i, a) in modes.enumerated() {
    for (j, b) in modes.enumerated() {
        check((a == b) == (i == j), "\(a) == \(b) is \(a == b)")
    }
}

let center = ControlCenter.shared
check(ControlCenter.shared === center, "ControlCenter.shared is not one object")
center.reloadControls(ofKind: "com.example.control")
center.reloadControls(ofKind: "")
center.reloadAllControls()

let handle = dlopen("/System/Library/Frameworks/WidgetKit.framework/WidgetKit", RTLD_NOW)
for name in ["WGWidgetUserInfoKeyKind", "WGWidgetUserInfoKeyFamily"] {
    let value = dlsym(handle, name)?.load(as: AnyObject?.self)
    check(value.map { "\($0)" } == name, "\(name) is \(String(describing: value))")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
