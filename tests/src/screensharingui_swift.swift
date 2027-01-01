// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The types of ScreenSharingUI have the layout that Screen Sharing was built for, and its functions answer as measured.
import Foundation
import ScreenSharingUI
import ScreenSharingUIShims
import SwiftUI

var failures = 0
func check(_ condition: Bool, _ what: String) {
    if !condition { print("FAIL: \(what)"); failures += 1 }
}

// The size, not the stride: another order of the members leaves only the stride as it is.
check(MemoryLayout<ScreenSharingQuality>.size == 1, "size of the quality")
check(MemoryLayout<DisplayTypeOption>.size == 24, "size of an option")
check(MemoryLayout<ScreenSharingQualityLabels>.size == 32, "size of the labels")
check(MemoryLayout<PromodeDisplayOptionsPickerView>.size == 32, "size of the picker")

for (raw, answer) in [(0, 0), (1, 1), (2, 1), (3, 1), (4, 0), (0x1_0000_0001, 0)] as [(UInt, UInt)] {
    check(ScreenSharingQuality(from: SSDisplayType(rawValue: raw)).displayType.rawValue == answer, "display type \(raw)")
}
let standard = ScreenSharingQuality(from: SSDisplayTypeStandard), pro = ScreenSharingQuality(from: SSDisplayTypeOneVirtual)
check(standard != pro && Set([standard, pro, pro]).count == 2, "two qualities")
check(ScreenSharingQuality.standardQualityLabels.title != ScreenSharingQuality.proQualityLabels.title, "titles differ")

for (max, ids) in [(0, [1, 2]), (1, [1]), (2, [1, 2]), (3, [1, 2])] as [(Int, [UInt])] {
    let options = DisplayTypeOption.proModeDisplayTypeOptions(maxVirtualDisplays: max)
    check(options.map(\.id.rawValue) == ids, "options for \(max) displays")
    check(options.first?.label == DisplayTypeOption.oneVirtualDisplayLabel, "label for one display")
}
check(DisplayTypeOption.oneVirtualDisplayLabel != DisplayTypeOption.twoVirtualDisplaysLabel, "labels differ")

var chosen = SSDisplayTypeOneVirtual
let picker = PromodeDisplayOptionsPickerView(
    displayType: Binding(get: { chosen }, set: { chosen = $0 }),
    displayTypeOptions: DisplayTypeOption.proModeDisplayTypeOptions(maxVirtualDisplays: 2))
picker.displayType = SSDisplayTypeTwoVirtual
check(chosen.rawValue == 2 && picker.displayType.rawValue == 2, "the picker writes through its binding")
_ = picker.body

check(NSClassFromString("SSDisplayConfiguration") != nil, "SSDisplayConfiguration")
if failures > 0 { exit(1) }
print("PASS: screensharingui_swift")
