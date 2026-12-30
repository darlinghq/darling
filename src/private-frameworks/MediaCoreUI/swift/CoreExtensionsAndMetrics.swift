// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public let NowPlayingBackdropGroupName: String = "com.apple.MediaCoreUI.NowPlayingBackdrop"

// MARK: - CoreGraphics & UIKit Extensions

extension CGFloat {
    public func roundValue(scale: CGFloat) -> CGFloat {
        guard scale > 0, isFinite, scale.isFinite else { return self }
        let scaled = self * scale
        guard scaled.isFinite else { return self }
        return scaled.rounded() / scale
    }
}

extension CGSize {
    public var aspectRatio: CGFloat {
        guard height != 0 else { return 0 }
        return width / height
    }

    public var description: String {
        "(\(width), \(height))"
    }

    public func scaled(_ factor: CGFloat) -> CGSize {
        CGSize(width: width * factor, height: height * factor)
    }
}

extension UIEdgeInsets {
    public init(directionalEdgeInsets: NSDirectionalEdgeInsets, layoutDirection: UIUserInterfaceLayoutDirection) {
        if layoutDirection == .rightToLeft {
            self.init(
                top: directionalEdgeInsets.top,
                left: directionalEdgeInsets.trailing,
                bottom: directionalEdgeInsets.bottom,
                right: directionalEdgeInsets.leading
            )
        } else {
            self.init(
                top: directionalEdgeInsets.top,
                left: directionalEdgeInsets.leading,
                bottom: directionalEdgeInsets.bottom,
                right: directionalEdgeInsets.trailing
            )
        }
    }

    public init(edges: UIRectEdge, inset: CGFloat) {
        self.init(
            top: edges.contains(.top) ? inset : 0,
            left: edges.contains(.left) ? inset : 0,
            bottom: edges.contains(.bottom) ? inset : 0,
            right: edges.contains(.right) ? inset : 0
        )
    }

    public func applyingLayoutDirection(_ direction: UIUserInterfaceLayoutDirection) -> UIEdgeInsets {
        if direction == .rightToLeft {
            return UIEdgeInsets(top: top, left: right, bottom: bottom, right: left)
        }
        return self
    }

    public func negated() -> UIEdgeInsets {
        UIEdgeInsets(top: -top, left: -left, bottom: -bottom, right: -right)
    }
}

extension UIKit.UIFont {
    public static func preferredFont(forTextStyle style: UIKit.UIFont.TextStyle, weight: UIKit.UIFont.Weight) -> UIKit.UIFont {
        let base = UIKit.UIFont.preferredFont(forTextStyle: style)
        return UIKit.UIFont.systemFont(ofSize: base.pointSize, weight: weight)
    }

    public static func emphasizedPreferredFont(forTextStyle style: UIKit.UIFont.TextStyle) -> UIKit.UIFont {
        let base = UIKit.UIFont.preferredFont(forTextStyle: style)
        return UIKit.UIFont.boldSystemFont(ofSize: base.pointSize)
    }
}

// MARK: - DeviceMetrics & TrailingBadge

public struct DeviceMetrics: Equatable {
    public enum Layout: Equatable, Hashable, Sendable {
        case compact
        case regular
        case regularExtended
    }

    public struct Padding: Equatable, Sendable {
        public var horizontal: CGFloat
        public var top: CGFloat
        public var bottom: CGFloat

        public init(horizontal: CGFloat = 0, top: CGFloat = 0, bottom: CGFloat = 0) {
            self.horizontal = horizontal
            self.top = top
            self.bottom = bottom
        }
    }

    public var size: CGSize?
    public var layout: Layout?
    public var padding: Padding

    public init(size: CGSize? = nil, layout: Layout? = nil, padding: Padding = Padding()) {
        self.size = size
        self.layout = layout
        self.padding = padding
    }
}

public struct TrailingBadge: Equatable, Hashable, Sendable {
    public let rawValue: String

    public init(rawValue: String) {
        self.rawValue = rawValue
    }

    public static var explicit: TrailingBadge { TrailingBadge(rawValue: "explicit") }
    public static var koreaAgeRestricted: TrailingBadge { TrailingBadge(rawValue: "koreaAgeRestricted") }
}

// MARK: - MCUINamespace & SwiftUI Environment / View Extensions

public struct MCUINamespace<Base> {
    public var base: Base

    public init(_ base: Base) {
        self.base = base
    }
}

private struct MCUIDeviceMetricsKey: EnvironmentKey {
    static let defaultValue = DeviceMetrics()
}

private struct MCUIMiniPlayerWidthKey: EnvironmentKey {
    static let defaultValue = NowPlayingMiniPlayerAccessoryLayout.WidthConstraint.unconstrained
}

private struct MCUINowPlayingHorizontalPaddingKey: EnvironmentKey {
    static let defaultValue: CGFloat = 0
}

private struct MCUINowPlayingDisplayedTrackSectionKey: EnvironmentKey {
    static let defaultValue: NowPlayingTrackSection? = nil
}

private struct MCUIHostedContentToggleConfigurationKey: EnvironmentKey {
    static let defaultValue: ToggleStyleConfiguration? = nil
}

private struct MCUIWaveformColorPaletteKey: EnvironmentKey {
    static let defaultValue = WaveformColorPalette(
        playingColor: .primary,
        pausedColor: .secondary,
        bufferingColorMin: .secondary,
        bufferingColorMax: .primary
    )
}

private struct MCUIWaveformSizeKey: EnvironmentKey {
    static let defaultValue: CGFloat? = nil
}

extension EnvironmentValues {
    public var mcui: MCUINamespace<EnvironmentValues> {
        get { MCUINamespace(self) }
        set { self = newValue.base }
    }
}

extension MCUINamespace where Base == EnvironmentValues {
    public var deviceMetrics: DeviceMetrics {
        get { base[MCUIDeviceMetricsKey.self] }
        set { base[MCUIDeviceMetricsKey.self] = newValue }
    }

    public var miniPlayerWidth: NowPlayingMiniPlayerAccessoryLayout.WidthConstraint {
        base[MCUIMiniPlayerWidthKey.self]
    }

    public var nowPlayingHorizontalPadding: CGFloat {
        get { base[MCUINowPlayingHorizontalPaddingKey.self] }
        set { base[MCUINowPlayingHorizontalPaddingKey.self] = newValue }
    }

    public var nowPlayingDisplayedTrackSection: NowPlayingTrackSection? {
        get { base[MCUINowPlayingDisplayedTrackSectionKey.self] }
        set { base[MCUINowPlayingDisplayedTrackSectionKey.self] = newValue }
    }

    public var hostedContentToggleConfiguration: ToggleStyleConfiguration? {
        get { base[MCUIHostedContentToggleConfigurationKey.self] }
        set { base[MCUIHostedContentToggleConfigurationKey.self] = newValue }
    }
}

extension View {
    public var mcui: MCUINamespace<Self> {
        MCUINamespace(self)
    }

    public func matchToNowPlayingView(
        _ id: NowPlayingGeometryIdentifier,
        properties: MatchedGeometryProperties = .frame,
        anchor: UnitPoint = .center
    ) -> some View {
        _ = (id, properties, anchor)
        return self
    }

    public func waveformColorPalette(_ palette: WaveformColorPalette) -> some View {
        environment(\.mcuiWaveformColorPalette, palette)
    }

    public func popover<Content: View>(
        isPresented: Binding<Bool>,
        permittedArrowDirections: UIPopoverArrowDirection = .any,
        isDismissable: Bool = true,
        passthroughViews: [UIView] = [],
        containerView: UIView? = nil,
        onAppear: ((UIView) -> Void)? = nil,
        onDismiss: ((UIView) -> Void)? = nil,
        @ViewBuilder content: @escaping () -> Content
    ) -> some View {
        _ = (isPresented, permittedArrowDirections, isDismissable, passthroughViews, containerView, onAppear, onDismiss, content)
        return self
    }
}

extension EnvironmentValues {
    fileprivate var mcuiWaveformColorPalette: WaveformColorPalette {
        get { self[MCUIWaveformColorPaletteKey.self] }
        set { self[MCUIWaveformColorPaletteKey.self] = newValue }
    }

    fileprivate var mcuiWaveformSize: CGFloat? {
        get { self[MCUIWaveformSizeKey.self] }
        set { self[MCUIWaveformSizeKey.self] = newValue }
    }
}

extension MCUINamespace where Base: View {
    public func glowEffect(isActive: Bool) -> some View {
        _ = isActive
        return base
    }

    public func waveformSize(_ size: CGFloat?) -> some View {
        base.environment(\.mcuiWaveformSize, size)
    }

    public func nowPlayingAutomationIdentifier(_ identifier: String) -> some View {
        _ = identifier
        return base
    }
}

extension UITabBarController {
    public var mcui: MCUINamespace<UITabBarController> {
        MCUINamespace(self)
    }
}

extension MCUINamespace where Base == UITabBarController {
    public func installNowPlayingView<Controller: NowPlayingController>(
        controller: Controller
    ) -> NowPlayingViewController<Controller> {
        NowPlayingViewController(controller: controller)
    }
}
