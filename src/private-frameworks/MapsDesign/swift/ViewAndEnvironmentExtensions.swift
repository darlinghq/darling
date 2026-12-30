// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

private struct _ShouldShowActionBarTrait: UITraitDefinition {
    static var defaultValue: Bool { false }
}

extension UIMutableTraits {
    public var shouldShowActionBar: Bool {
        get { self[_ShouldShowActionBarTrait.self] }
        set { self[_ShouldShowActionBarTrait.self] = newValue }
    }
}

private struct _ShouldShowActionBarKey: EnvironmentKey {
    static let defaultValue: Bool = false
}

private struct _ListCellAccessoryTapHandlerKey: EnvironmentKey {
    static let defaultValue: (AccessoryType) -> Void = { _ in }
}

extension EnvironmentValues {
    public var shouldShowActionBar: Bool {
        get { self[_ShouldShowActionBarKey.self] }
        set { self[_ShouldShowActionBarKey.self] = newValue }
    }

    public var listCellAccessoryTapHandler: (AccessoryType) -> Void {
        get { self[_ListCellAccessoryTapHandlerKey.self] }
        set { self[_ListCellAccessoryTapHandlerKey.self] = newValue }
    }
}

extension View {
    public func mapsDesignAXContainer(withID id: MapsDesignAccessibilityString) -> some View {
        self.accessibilityElement(children: .contain)
            .accessibilityIdentifier(id.identifierString)
    }

    public func mapsDesignAXCombinedContainer(withID id: MapsDesignAccessibilityString) -> some View {
        self.accessibilityElement(children: .combine)
            .accessibilityIdentifier(id.identifierString)
    }

    public func mapsDesignAXID(
        _ id: MapsDesignAccessibilityString
    ) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        self.accessibilityIdentifier(id.identifierString)
    }

    public func insetGroupedSectionBackground(cornerRadius: CGFloat) -> some View {
        let clampedRadius = cornerRadius.isFinite ? max(0, cornerRadius) : 0
        return self.background {
            InsetGroupedUIPlatter(
                topLeft: clampedRadius,
                topRight: clampedRadius,
                bottomLeft: clampedRadius,
                bottomRight: clampedRadius
            )
        }
    }

    public func actionBar(
        _ model: ActionBarViewModel,
        onSelect: @escaping (ActionBarItemViewModel, UIView?) -> Void
    ) -> some View {
        self
    }
}
