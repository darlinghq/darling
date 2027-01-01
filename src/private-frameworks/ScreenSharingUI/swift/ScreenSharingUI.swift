// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import ScreenSharingUIShims
import SwiftUI

/// A name and an explanation of a quality, for a menu or a dialog.
public struct ScreenSharingQualityLabels {
    public let title: String
    public let description: String
}

/// The two kinds of session: the displays of the other Mac as they are, or virtual displays.
// Screen Sharing knows the layout of the types here, so the order and number of their members matter: PROVENANCE.md.
public enum ScreenSharingQuality: Hashable {
    case standard
    case pro

    public init(from displayType: SSDisplayType) {
        switch displayType.rawValue {
        case 1...3: self = .pro
        default: self = .standard
        }
    }

    public var displayType: SSDisplayType { self == .pro ? SSDisplayTypeOneVirtual : SSDisplayTypeStandard }

    public static let standardQualityLabels = ScreenSharingQualityLabels(
        title: "Standard", description: "Works on most networks and shows the displays of the other Mac.")
    public static let proQualityLabels = ScreenSharingQualityLabels(
        title: "High Performance", description: "Needs a fast network and uses virtual displays.")
    public static let displayTypeLabel = "Virtual displays:"
}

/// One choice in the menu of virtual displays.
public struct DisplayTypeOption: Identifiable {
    public let id: SSDisplayType
    public let label: String

    public static var oneVirtualDisplayLabel: String { "One display" }
    public static var twoVirtualDisplaysLabel: String { "Two displays" }

    /// The choices for a Mac that can show at most `maxVirtualDisplays`; only 1 leaves out the second.
    public static func proModeDisplayTypeOptions(maxVirtualDisplays: Int) -> [DisplayTypeOption] {
        let one = DisplayTypeOption(id: SSDisplayTypeOneVirtual, label: oneVirtualDisplayLabel)
        let two = DisplayTypeOption(id: SSDisplayTypeTwoVirtual, label: twoVirtualDisplaysLabel)
        return maxVirtualDisplays == 1 ? [one] : [one, two]
    }
}

/// The menu of virtual displays.
public struct PromodeDisplayOptionsPickerView: View {
    @Binding public var displayType: SSDisplayType
    public let displayTypeOptions: [DisplayTypeOption]

    public init(displayType: Binding<SSDisplayType>, displayTypeOptions: [DisplayTypeOption]) {
        _displayType = displayType
        self.displayTypeOptions = displayTypeOptions
    }

    public var body: some View {
        Picker(ScreenSharingQuality.displayTypeLabel, selection: Binding(
            get: { displayType.rawValue }, set: { displayType = SSDisplayType(rawValue: $0) })) {
            ForEach(displayTypeOptions) { Text($0.label).tag($0.id.rawValue) }
        }
    }
}

extension SSDisplayType: @retroactive Hashable {}
