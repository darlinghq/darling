// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Content configurations and content views, the list content configuration and background configurations.
// Rendering is done by the Objective-C list content view and cells; the values here are translated to their
// Objective-C forms.

import Foundation
import ObjectiveC

public protocol UIContentConfiguration {
    func makeContentView() -> any UIView & UIContentView
    func updated(for state: any UIConfigurationState) -> Self
}

public protocol UIContentView: NSObjectProtocol {
    var configuration: any UIContentConfiguration { get set }
    func supports(_ configuration: any UIContentConfiguration) -> Bool
}

extension UIContentView {
    public func supports(_ configuration: any UIContentConfiguration) -> Bool {
        return type(of: configuration) == type(of: self.configuration)
    }
}

public struct UIListContentConfiguration: UIContentConfiguration, Hashable {
    public struct ImageProperties: Hashable {
        public var preferredSymbolConfiguration: UIImage.SymbolConfiguration?
        public var tintColor: UIColor?
        public var tintColorTransformer: UIConfigurationColorTransformer?
        public func resolvedTintColor(for tintColor: UIColor) -> UIColor {
            let color = self.tintColor ?? tintColor
            return tintColorTransformer?(color) ?? color
        }
        public var cornerRadius: CGFloat = 0
        public var maximumSize: CGSize = .zero
        public var reservedLayoutSize: CGSize = .zero
        public var accessibilityIgnoresInvertColors = false
        public var strokeColor: UIColor?
        public var strokeColorTransformer: UIConfigurationColorTransformer?
        public func resolvedStrokeColor(for tintColor: UIColor) -> UIColor {
            let color = strokeColor ?? tintColor
            return strokeColorTransformer?(color) ?? color
        }
        public var strokeWidth: CGFloat = 0
        public static let standardDimension: CGFloat = -1

        public static func == (a: ImageProperties, b: ImageProperties) -> Bool {
            return a.tintColor == b.tintColor && a.cornerRadius == b.cornerRadius && a.strokeColor == b.strokeColor && a.strokeWidth == b.strokeWidth && a.accessibilityIgnoresInvertColors == b.accessibilityIgnoresInvertColors
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(tintColor)
            hasher.combine(cornerRadius)
            hasher.combine(strokeColor)
            hasher.combine(strokeWidth)
            hasher.combine(accessibilityIgnoresInvertColors)
        }
    }

    public struct TextProperties: Hashable {
        public enum TextAlignment: Hashable {
            case natural, center, justified
        }

        public enum TextTransform: Hashable {
            case none, uppercase, lowercase, capitalized
        }

        public var font: UIFont
        public var color: UIColor
        public var colorTransformer: UIConfigurationColorTransformer?
        public func resolvedColor() -> UIColor {
            return colorTransformer?(color) ?? color
        }
        public var alignment = TextAlignment.natural
        public var lineBreakMode: NSLineBreakMode = .byTruncatingTail
        public var numberOfLines = 0
        public var adjustsFontSizeToFitWidth = false
        public var minimumScaleFactor: CGFloat = 0
        public var allowsDefaultTighteningForTruncation = false
        public var adjustsFontForContentSizeCategory = true
        public var showsExpansionTextWhenTruncated = false
        public var transform = TextTransform.none

        public static func == (a: TextProperties, b: TextProperties) -> Bool {
            return a.font == b.font && a.color == b.color && a.numberOfLines == b.numberOfLines && a.alignment == b.alignment && a.transform == b.transform
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(font)
            hasher.combine(color)
            hasher.combine(numberOfLines)
            hasher.combine(alignment)
            hasher.combine(transform)
        }

        init(font: UIFont, color: UIColor) {
            self.font = font
            self.color = color
        }

        func apply(_ text: String) -> String {
            switch transform {
            case .none: return text
            case .uppercase: return text.localizedUppercase
            case .lowercase: return text.localizedLowercase
            case .capitalized: return text.localizedCapitalized
            }
        }
    }

    enum Kind: Hashable {
        case cell, subtitle, value, plainHeader, plainFooter, groupedHeader, groupedFooter, sidebarCell
    }

    let kind: Kind
    public var image: UIImage?
    public var imageProperties = ImageProperties()
    public var text: String?
    public var attributedText: NSAttributedString?
    public var textProperties: TextProperties
    public var secondaryText: String?
    public var secondaryAttributedText: NSAttributedString?
    public var secondaryTextProperties: TextProperties
    public var axesPreservingSuperviewLayoutMargins: UIAxis = []
    public var directionalLayoutMargins = NSDirectionalEdgeInsets(top: 11, leading: 16, bottom: 11, trailing: 16)
    public var prefersSideBySideTextAndSecondaryText: Bool
    public var imageToTextPadding: CGFloat = 16
    public var textToSecondaryTextHorizontalPadding: CGFloat = 16
    public var textToSecondaryTextVerticalPadding: CGFloat = 2
    public var alpha: CGFloat = 1


    public static func == (a: UIListContentConfiguration, b: UIListContentConfiguration) -> Bool {
        return a.kind == b.kind && a.text == b.text && a.secondaryText == b.secondaryText && a.attributedText == b.attributedText && a.secondaryAttributedText == b.secondaryAttributedText && a.image == b.image && a.textProperties == b.textProperties && a.secondaryTextProperties == b.secondaryTextProperties && a.imageProperties == b.imageProperties && a.alpha == b.alpha
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(kind)
        hasher.combine(text)
        hasher.combine(secondaryText)
        hasher.combine(attributedText)
        hasher.combine(secondaryAttributedText)
        hasher.combine(image)
        hasher.combine(textProperties)
        hasher.combine(secondaryTextProperties)
        hasher.combine(imageProperties)
        hasher.combine(alpha)
    }

    init(kind: Kind) {
        self.kind = kind
        let header = kind == .plainHeader || kind == .groupedHeader
        let footer = kind == .plainFooter || kind == .groupedFooter
        textProperties = TextProperties(font: UIFont.systemFont(ofSize: header ? 13 : (footer ? 12 : 17),
                                                          weight: header ? .semibold : .regular),
                                        color: footer || kind == .groupedHeader ? .secondaryLabel : .label)
        secondaryTextProperties = TextProperties(font: UIFont.systemFont(ofSize: kind == .value ? 17 : 12),
                                                 color: .secondaryLabel)
        prefersSideBySideTextAndSecondaryText = kind == .value
    }

    public static func cell() -> UIListContentConfiguration { return .init(kind: .cell) }
    public static func subtitleCell() -> UIListContentConfiguration { return .init(kind: .subtitle) }
    public static func valueCell() -> UIListContentConfiguration { return .init(kind: .value) }
    public static func header() -> UIListContentConfiguration { return .init(kind: .groupedHeader) }
    public static func footer() -> UIListContentConfiguration { return .init(kind: .groupedFooter) }
    public static func prominentInsetGroupedHeader() -> UIListContentConfiguration { return .init(kind: .groupedHeader) }
    public static func extraProminentInsetGroupedHeader() -> UIListContentConfiguration { return .init(kind: .groupedHeader) }
    public static func accompaniedSidebarCell() -> UIListContentConfiguration { return .init(kind: .sidebarCell) }
    public static func accompaniedSidebarSubtitleCell() -> UIListContentConfiguration { return .init(kind: .sidebarCell) }
    public static func plainHeader() -> UIListContentConfiguration { return .init(kind: .plainHeader) }
    public static func plainFooter() -> UIListContentConfiguration { return .init(kind: .plainFooter) }
    public static func groupedHeader() -> UIListContentConfiguration { return .init(kind: .groupedHeader) }
    public static func groupedFooter() -> UIListContentConfiguration { return .init(kind: .groupedFooter) }
    public static func sidebarCell() -> UIListContentConfiguration { return .init(kind: .sidebarCell) }
    public static func sidebarSubtitleCell() -> UIListContentConfiguration { return .init(kind: .sidebarCell) }
    public static func sidebarHeader() -> UIListContentConfiguration { return .init(kind: .plainHeader) }

    public func makeContentView() -> any UIView & UIContentView {
        return __UIListContentView(configuration: self)
    }

    public func updated(for state: any UIConfigurationState) -> UIListContentConfiguration {
        var result = self
        if let cell = state as? UICellConfigurationState, cell.isDisabled {
            result.textProperties.color = .tertiaryLabel
            result.secondaryTextProperties.color = .tertiaryLabel
        }
        return result
    }

    var _objc: __UIListContentConfiguration {
        let object: __UIListContentConfiguration
        switch kind {
        case .cell: object = __UIListContentConfiguration.cell()
        case .subtitle: object = __UIListContentConfiguration.subtitleCell()
        case .value: object = __UIListContentConfiguration.valueCell()
        case .plainHeader, .plainFooter: object = __UIListContentConfiguration.plainHeader()
        case .groupedHeader, .groupedFooter: object = __UIListContentConfiguration.groupedHeader()
        case .sidebarCell: object = __UIListContentConfiguration.sidebarCell()
        }
        object.text = text.map(textProperties.apply)
        object.attributedText = attributedText
        object.secondaryText = secondaryText.map(secondaryTextProperties.apply)
        object.image = image
        for (from, to) in [(textProperties, object.textProperties),
                           (secondaryTextProperties, object.secondaryTextProperties)] {
            to.font = from.font
            to.color = from.resolvedColor()
            to.numberOfLines = from.numberOfLines
            to.alignment = from.alignment == .center ? .center : (from.alignment == .justified ? .justified : .natural)
        }
        object.imageProperties.maximumSize = imageProperties.maximumSize
        object.imageProperties.cornerRadius = imageProperties.cornerRadius
        object.imageProperties.tintColor = imageProperties.tintColor
        object.directionalLayoutMargins = directionalLayoutMargins
        object.imageToTextPadding = imageToTextPadding
        object.textToSecondaryTextVerticalPadding = textToSecondaryTextVerticalPadding
        object.prefersSideBySideTextAndSecondaryText = prefersSideBySideTextAndSecondaryText
        return object
    }
}

extension UIListContentConfiguration.ImageProperties: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { return "ImageProperties(maximumSize: \(maximumSize), cornerRadius: \(cornerRadius))" }
    public var debugDescription: String { return description }
    public var customMirror: Mirror { return Mirror(self, children: ["maximumSize": maximumSize, "cornerRadius": cornerRadius]) }
}

extension UIListContentConfiguration.TextProperties: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { return "TextProperties(font: \(font), numberOfLines: \(numberOfLines))" }
    public var debugDescription: String { return description }
    public var customMirror: Mirror { return Mirror(self, children: ["font": font, "color": color]) }
}

extension UIListContentConfiguration: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { return "UIListContentConfiguration(text: \(text ?? ""))" }
    public var debugDescription: String { return description }
    public var customMirror: Mirror {
        return Mirror(self, children: ["text": text as Any, "secondaryText": secondaryText as Any, "image": image as Any])
    }
}

private var listConfigurationKey: UInt8 = 0

extension UIListContentView: UIContentView {
    public func supports(_ configuration: any UIContentConfiguration) -> Bool {
        return configuration is UIListContentConfiguration
    }

    public var configuration: any UIContentConfiguration {
        get { return _associated(&listConfigurationKey, UIListContentConfiguration.self) ?? UIListContentConfiguration.cell() }
        set {
            guard let value = newValue as? UIListContentConfiguration else {
                return
            }
            _associate(&listConfigurationKey, value)
            __configuration = value._objc
        }
    }

    public convenience init(configuration: UIListContentConfiguration) {
        self.init(__configuration: configuration._objc)
        _associate(&listConfigurationKey, configuration)
    }
}

typealias __UIListContentView = UIListContentView

// MARK: - Backgrounds

public struct UIShadowProperties: Hashable {
    public var color: UIColor = .black
    public var opacity: CGFloat = 0
    public var radius: CGFloat = 0
    public var offset: CGSize = .zero
    public var path: UIBezierPath?
}

public struct UIBackgroundConfiguration: Hashable {
    enum Kind: Hashable {
        case clear, plainCell, groupedCell, sidebarCell, plainHeaderFooter, groupedHeaderFooter
    }

    let kind: Kind
    public var customView: UIView?
    public var cornerRadius: CGFloat = 0
    public var backgroundInsets = NSDirectionalEdgeInsets()
    public var edgesAddingLayoutMarginsToBackgroundInsets = NSDirectionalRectEdge()
    public var backgroundColor: UIColor?
    public var backgroundColorTransformer: UIConfigurationColorTransformer?
    public var visualEffect: UIVisualEffect?
    public var image: UIImage?
    public var imageContentMode: UIView.ContentMode = .scaleToFill
    public var strokeColor: UIColor?
    public var strokeColorTransformer: UIConfigurationColorTransformer?
    public var strokeWidth: CGFloat = 0
    public var strokeOutset: CGFloat = 0
    public var shadowProperties = UIShadowProperties()


    public static func == (a: UIBackgroundConfiguration, b: UIBackgroundConfiguration) -> Bool {
        return a.kind == b.kind && a.customView == b.customView && a.cornerRadius == b.cornerRadius && a.backgroundColor == b.backgroundColor && a.image == b.image && a.strokeColor == b.strokeColor && a.strokeWidth == b.strokeWidth && a.strokeOutset == b.strokeOutset && a.visualEffect == b.visualEffect && a.shadowProperties == b.shadowProperties
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(kind)
        hasher.combine(customView)
        hasher.combine(cornerRadius)
        hasher.combine(backgroundColor)
        hasher.combine(image)
        hasher.combine(strokeColor)
        hasher.combine(strokeWidth)
        hasher.combine(strokeOutset)
        hasher.combine(visualEffect)
        hasher.combine(shadowProperties)
    }

    init(kind: Kind) {
        self.kind = kind
        switch kind {
        case .groupedCell: backgroundColor = .secondarySystemGroupedBackground
        case .plainCell, .plainHeaderFooter: backgroundColor = .systemBackground
        case .clear: backgroundColor = .clear
        default: backgroundColor = nil
        }
    }

    init(_ object: __UIBackgroundConfiguration) {
        self.init(kind: .clear)
        customView = object.customView
        cornerRadius = object.cornerRadius
        backgroundInsets = object.backgroundInsets
        edgesAddingLayoutMarginsToBackgroundInsets = NSDirectionalRectEdge(
            rawValue: UInt(object.edgesAddingLayoutMarginsToBackgroundInsets))
        backgroundColor = object.backgroundColor
        backgroundColorTransformer = object.backgroundColorTransformer.map { UIConfigurationColorTransformer($0) }
        visualEffect = object.visualEffect
        image = object.image
        imageContentMode = object.imageContentMode
        strokeColor = object.strokeColor
        strokeColorTransformer = object.strokeColorTransformer.map { UIConfigurationColorTransformer($0) }
        strokeWidth = object.strokeWidth
        strokeOutset = object.strokeOutset
    }

    public static func clear() -> UIBackgroundConfiguration { return .init(kind: .clear) }
    public static func listCell() -> UIBackgroundConfiguration { return .init(kind: .plainCell) }
    public static func listHeader() -> UIBackgroundConfiguration { return .init(kind: .plainHeaderFooter) }
    public static func listFooter() -> UIBackgroundConfiguration { return .init(kind: .plainHeaderFooter) }
    public static func listAccompaniedSidebarCell() -> UIBackgroundConfiguration { return .init(kind: .sidebarCell) }
    public static func listPlainCell() -> UIBackgroundConfiguration { return .init(kind: .plainCell) }
    public static func listPlainHeaderFooter() -> UIBackgroundConfiguration { return .init(kind: .plainHeaderFooter) }
    public static func listGroupedCell() -> UIBackgroundConfiguration { return .init(kind: .groupedCell) }
    public static func listGroupedHeaderFooter() -> UIBackgroundConfiguration { return .init(kind: .groupedHeaderFooter) }
    public static func listSidebarHeader() -> UIBackgroundConfiguration { return .init(kind: .sidebarCell) }
    public static func listSidebarCell() -> UIBackgroundConfiguration { return .init(kind: .sidebarCell) }

    public func updated(for state: any UIConfigurationState) -> UIBackgroundConfiguration {
        var result = self
        if let cell = state as? UICellConfigurationState, kind != .clear, cell.isSelected || cell.isHighlighted {
            result.backgroundColor = .systemFill
        }
        return result
    }

    public func resolvedBackgroundColor(for tintColor: UIColor) -> UIColor {
        let color = backgroundColor ?? tintColor
        return backgroundColorTransformer?(color) ?? color
    }

    public func resolvedStrokeColor(for tintColor: UIColor) -> UIColor {
        let color = strokeColor ?? tintColor
        return strokeColorTransformer?(color) ?? color
    }

    var _objc: __UIBackgroundConfiguration {
        let object = __UIBackgroundConfiguration.clear()
        object.backgroundColor = backgroundColor.map { backgroundColorTransformer?($0) ?? $0 }
        object.strokeColor = strokeColor.map { strokeColorTransformer?($0) ?? $0 }
        object.strokeWidth = strokeWidth
        object.cornerRadius = cornerRadius
        object.backgroundInsets = backgroundInsets
        object.customView = customView
        object.edgesAddingLayoutMarginsToBackgroundInsets = Int(edgesAddingLayoutMarginsToBackgroundInsets.rawValue)
        object.visualEffect = visualEffect
        object.image = image
        object.imageContentMode = imageContentMode
        object.strokeOutset = strokeOutset
        return object
    }
}

extension UIBackgroundConfiguration: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { return "UIBackgroundConfiguration(cornerRadius: \(cornerRadius))" }
    public var debugDescription: String { return description }
    public var customMirror: Mirror {
        return Mirror(self, children: ["backgroundColor": backgroundColor as Any, "cornerRadius": cornerRadius])
    }
}
