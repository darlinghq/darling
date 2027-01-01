// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public enum MapsDesignAccessibilityString: Equatable, Hashable, Sendable {
    case titleLabel
    case subtitleLabel
    case tertiaryLabel
    case selected
    case cell(String)
    case list(String)
    case tile(String)
    case view(String)
    case label(String)
    case button(String)
    case custom(String)
    case header(String)

    internal var identifierString: String {
        switch self {
        case .titleLabel: return "MapsDesign.TitleLabel"
        case .subtitleLabel: return "MapsDesign.SubtitleLabel"
        case .tertiaryLabel: return "MapsDesign.TertiaryLabel"
        case .selected: return "MapsDesign.Selected"
        case .cell(let name): return "MapsDesign.Cell.\(name)"
        case .list(let name): return "MapsDesign.List.\(name)"
        case .tile(let name): return "MapsDesign.Tile.\(name)"
        case .view(let name): return "MapsDesign.View.\(name)"
        case .label(let name): return "MapsDesign.Label.\(name)"
        case .button(let name): return "MapsDesign.Button.\(name)"
        case .custom(let name): return name
        case .header(let name): return "MapsDesign.Header.\(name)"
        }
    }
}

public struct ImageProvidingSpecs: Equatable, Hashable, Sendable {
    public let displayScale: CGFloat
    public let preferredSize: CGSize
    public let darkMode: Bool

    public init(
        displayScale: CGFloat = 1.0,
        preferredSize: CGSize = .zero,
        darkMode: Bool = false
    ) {
        self.displayScale = displayScale
        self.preferredSize = preferredSize
        self.darkMode = darkMode
    }
}

public protocol ImageProviding: Hashable {
    func placeholderImage(for specs: ImageProvidingSpecs) -> UIImage?
    func fetchImage(for specs: ImageProvidingSpecs, imageLoaded: @escaping (UIImage?) -> Void)
}

extension UIImage: ImageProviding {
    public func placeholderImage(for specs: ImageProvidingSpecs) -> UIImage? {
        self
    }

    public func fetchImage(for specs: ImageProvidingSpecs, imageLoaded: @escaping (UIImage?) -> Void) {
        imageLoaded(self)
    }

    public static func mapsDesignImage(_ name: String) -> UIImage? {
        guard !name.isEmpty else { return nil }
        return UIImage(named: name)
    }
}

extension Optional: ImageProviding where Wrapped: UIImage {
    public func placeholderImage(for specs: ImageProvidingSpecs) -> UIImage? {
        self
    }

    public func fetchImage(for specs: ImageProvidingSpecs, imageLoaded: @escaping (UIImage?) -> Void) {
        imageLoaded(self)
    }
}

extension Color {
    public static func mapsDesignColor(_ name: String) -> Color {
        switch name.lowercased() {
        case "blue", "tint", "accent":
            return .blue
        case "red", "destructive":
            return .red
        case "green":
            return .green
        case "orange":
            return .orange
        case "yellow":
            return .yellow
        case "gray", "grey", "secondary":
            return .gray
        case "black":
            return .black
        case "white":
            return .white
        case "clear":
            return .clear
        default:
            return .primary
        }
    }
}

open class ImageComposerViewModel {
    public let image: UIImage?
    public let colorGradient: (start: Color, end: Color)

    public init(image: UIImage?, colorGradient: (start: Color, end: Color)) {
        self.image = image
        self.colorGradient = colorGradient
    }

    public static func cityPlaceholder(
        image: UIImage?,
        colorGradient: (start: Color, end: Color)
    ) -> ImageComposerViewModel {
        ImageComposerViewModel(image: image, colorGradient: colorGradient)
    }
}

public enum OfflineState: Equatable, Hashable, Sendable {
    case notDownloaded
    case downloaded
}

public enum CardHeaderSize: Equatable, Hashable, Sendable {
    case medium
    case large
}

public enum CardHeaderExpansionState: Double, Equatable, Hashable, Sendable {
    case Mini = 0.0
    case Docked = 0.5
    case Expanded = 1.0
}

public enum CenteredCardHeaderBackgroundImageStyle: Equatable, Hashable, Sendable {
    case fadedBlurred
}

public enum CarInputType: Equatable, Hashable, Sendable {
    case touch
    case knob
    case unknown
}

public struct VerticalSpacing: View {
    public struct SpacingSize {
        public static var large: Double { 16 }
        public static var small: Double { 8 }
    }

    public enum SpacingType: Equatable, Hashable, Sendable {
        case small
        case large
    }

    public let type: SpacingType

    public init(_ type: SpacingType) {
        self.type = type
    }

    public var body: some View {
        let height = type == .large ? SpacingSize.large : SpacingSize.small
        Color.clear.frame(height: CGFloat(height))
    }
}

public struct Badge: View {
    public let text: String

    public init(text: String) {
        self.text = text
    }

    public var body: some View {
        Text(text)
            .font(.caption)
            .padding(.horizontal, 6)
            .padding(.vertical, 2)
    }
}

public struct InsetGroupedUIPlatter: View {
    public let topLeft: CGFloat
    public let topRight: CGFloat
    public let bottomLeft: CGFloat
    public let bottomRight: CGFloat

    private static func clampRadius(_ value: CGFloat) -> CGFloat {
        value.isFinite ? max(0, value) : 0
    }

    public init(topLeft: CGFloat, topRight: CGFloat, bottomLeft: CGFloat, bottomRight: CGFloat) {
        self.topLeft = Self.clampRadius(topLeft)
        self.topRight = Self.clampRadius(topRight)
        self.bottomLeft = Self.clampRadius(bottomLeft)
        self.bottomRight = Self.clampRadius(bottomRight)
    }

    public var body: some View {
        Color.clear
    }
}

public struct EnrichmentBackgroundModifier: ViewModifier {
    public init() {}

    public func body(content: Content) -> some View {
        content
    }
}

public struct MapsDesignImage: View {
    public let imageProvider: any ImageProviding
    public let aspectRatio: ContentMode
    public let imageAlignment: Alignment
    public let resizable: Bool
    public let placeholderContentViewBuilder: (() -> any View)?
    public let onImageLoaded: (() -> Void)?

    public init(
        imageProvider: any ImageProviding,
        aspectRatio: ContentMode,
        imageAlignment: Alignment,
        resizable: Bool,
        placeholderContentViewBuilder: (() -> any View)?,
        onImageLoaded: (() -> Void)?
    ) {
        self.imageProvider = imageProvider
        self.aspectRatio = aspectRatio
        self.imageAlignment = imageAlignment
        self.resizable = resizable
        self.placeholderContentViewBuilder = placeholderContentViewBuilder
        self.onImageLoaded = onImageLoaded
    }

    public var body: some View {
        if let placeholder = placeholderContentViewBuilder {
            AnyView(placeholder())
        } else {
            Color.clear
        }
    }
}
