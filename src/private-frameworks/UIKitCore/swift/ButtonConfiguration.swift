// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// UIButton.Configuration. It is applied to the button through the title, image and layer properties UIButton has.

import Foundation
import ObjectiveC

extension UIConfigurationColorTransformer {
    public static let grayscale = UIConfigurationColorTransformer { color in
        var white: CGFloat = 0, alpha: CGFloat = 0
        return color.getWhite(&white, alpha: &alpha) ? UIColor(white: white, alpha: alpha) : color
    }
    public static let preferredTint = UIConfigurationColorTransformer { $0 }
    public static let monochromeTint = UIConfigurationColorTransformer { $0 }
}

extension UIButton {
    public struct Configuration: Hashable {
        public enum Size { case mini, small, medium, large }
        public enum TitleAlignment { case automatic, leading, center, trailing }
        public enum CornerStyle { case fixed, dynamic, small, medium, large, capsule }
        public enum MacIdiomStyle { case automatic, bordered, borderless, borderlessTinted }
        public enum Indicator { case automatic, none, popup }

        enum Kind: Hashable {
            case plain, tinted, gray, filled, glass, prominentGlass, clearGlass, prominentClearGlass
        }

        let kind: Kind
        public var background: UIBackgroundConfiguration
        public var cornerStyle = CornerStyle.dynamic
        public var buttonSize = Size.medium
        public var macIdiomStyle = MacIdiomStyle.automatic
        public var baseForegroundColor: UIColor?
        public var baseBackgroundColor: UIColor?
        public var image: UIImage?
        public var imageColorTransformer: UIConfigurationColorTransformer?
        public var preferredSymbolConfigurationForImage: UIImage.SymbolConfiguration?
        public var showsActivityIndicator = false
        public var activityIndicatorColorTransformer: UIConfigurationColorTransformer?
        private var plainTitle: String?
        private var richTitle: AttributedString?
        public var title: String? {
            get { return plainTitle ?? richTitle.map { String($0.characters) } }
            set { plainTitle = newValue; richTitle = nil }
        }
        public var attributedTitle: AttributedString? {
            get { return richTitle }
            set { richTitle = newValue; plainTitle = nil }
        }
        public var titleTextAttributesTransformer: UIConfigurationTextAttributesTransformer?
        private var plainSubtitle: String?
        private var richSubtitle: AttributedString?
        public var subtitle: String? {
            get { return plainSubtitle ?? richSubtitle.map { String($0.characters) } }
            set { plainSubtitle = newValue; richSubtitle = nil }
        }
        public var attributedSubtitle: AttributedString? {
            get { return richSubtitle }
            set { richSubtitle = newValue; plainSubtitle = nil }
        }
        public var subtitleTextAttributesTransformer: UIConfigurationTextAttributesTransformer?
        public var indicator = Indicator.automatic
        public var indicatorColorTransformer: UIConfigurationColorTransformer?
        public var contentInsets = NSDirectionalEdgeInsets(top: 7, leading: 12, bottom: 7, trailing: 12)
        public var imagePlacement: NSDirectionalRectEdge = .leading
        public var imagePadding: CGFloat = 0
        public var titlePadding: CGFloat = 0
        public var titleAlignment = TitleAlignment.automatic
        public var automaticallyUpdateForSelection = true
        public var titleLineBreakMode: NSLineBreakMode = .byWordWrapping
        public var subtitleLineBreakMode: NSLineBreakMode = .byWordWrapping
        public var imageReservation: CGFloat = 0

        init(kind: Kind) {
            self.kind = kind
            background = UIBackgroundConfiguration.clear()
            background.cornerRadius = 6
        }

        public static func == (a: Configuration, b: Configuration) -> Bool {
            return a.kind == b.kind
                && a.background == b.background
                && a.cornerStyle == b.cornerStyle
                && a.buttonSize == b.buttonSize
                && a.title == b.title
                && a.subtitle == b.subtitle
                && a.image == b.image
                && a.baseForegroundColor == b.baseForegroundColor
                && a.baseBackgroundColor == b.baseBackgroundColor
                && a.contentInsets.top == b.contentInsets.top
                && a.contentInsets.leading == b.contentInsets.leading
                && a.contentInsets.bottom == b.contentInsets.bottom
                && a.contentInsets.trailing == b.contentInsets.trailing
                && a.imagePlacement.rawValue == b.imagePlacement.rawValue
                && a.imagePadding == b.imagePadding
                && a.titlePadding == b.titlePadding
                && a.titleAlignment == b.titleAlignment
                && a.showsActivityIndicator == b.showsActivityIndicator
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(kind)
            hasher.combine(background)
            hasher.combine(cornerStyle)
            hasher.combine(buttonSize)
            hasher.combine(title)
            hasher.combine(subtitle)
            hasher.combine(image)
            hasher.combine(baseForegroundColor)
            hasher.combine(baseBackgroundColor)
            hasher.combine(contentInsets.top)
            hasher.combine(contentInsets.leading)
            hasher.combine(contentInsets.bottom)
            hasher.combine(contentInsets.trailing)
            hasher.combine(imagePlacement.rawValue)
            hasher.combine(imagePadding)
            hasher.combine(titlePadding)
            hasher.combine(titleAlignment)
            hasher.combine(showsActivityIndicator)
        }

        public mutating func setDefaultContentInsets() {
            contentInsets = NSDirectionalEdgeInsets(top: 7, leading: 12, bottom: 7, trailing: 12)
        }

        public static func plain() -> Configuration { return .init(kind: .plain) }
        public static func tinted() -> Configuration { return .init(kind: .tinted) }
        public static func gray() -> Configuration { return .init(kind: .gray) }
        public static func filled() -> Configuration { return .init(kind: .filled) }
        public static func borderless() -> Configuration { return .init(kind: .plain) }
        public static func bordered() -> Configuration { return .init(kind: .gray) }
        public static func borderedTinted() -> Configuration { return .init(kind: .tinted) }
        public static func borderedProminent() -> Configuration { return .init(kind: .filled) }
        public static func glass() -> Configuration { return .init(kind: .glass) }
        public static func prominentGlass() -> Configuration { return .init(kind: .prominentGlass) }
        public static func clearGlass() -> Configuration { return .init(kind: .clearGlass) }
        public static func prominentClearGlass() -> Configuration { return .init(kind: .prominentClearGlass) }

        public func updated(for button: UIButton) -> Configuration {
            return self
        }

        // The colors the style gives when the configuration does not override them.
        var resolvedForeground: UIColor {
            if let color = baseForegroundColor { return color }
            switch kind {
            case .filled, .prominentGlass, .prominentClearGlass: return .white
            case .gray, .glass, .clearGlass: return .label
            default: return .systemBlue
            }
        }

        var resolvedBackground: UIColor? {
            if let color = background.backgroundColor { return color }
            switch kind {
            case .filled, .prominentGlass, .prominentClearGlass: return baseBackgroundColor ?? .systemBlue
            case .tinted: return (baseBackgroundColor ?? .systemBlue).withAlphaComponent(0.15)
            case .gray, .glass, .clearGlass: return baseBackgroundColor ?? .systemFill
            case .plain: return baseBackgroundColor
            }
        }
    }
}

private var buttonConfigurationKey: UInt8 = 0

extension UIButton {
    public convenience init(configuration: UIButton.Configuration, primaryAction: UIAction? = nil) {
        self.init(frame: .zero)
        self.configuration = configuration
        if let action = primaryAction {
            addAction(action, for: .primaryActionTriggered)
            if configuration.title == nil {
                setTitle(action.title, for: [])
            }
            if configuration.image == nil {
                setImage(action.image, for: [])
            }
        }
    }

    public convenience init(type buttonType: UIButton.ButtonType = .system, primaryAction: UIAction?) {
        self.init(type: buttonType)
        if let action = primaryAction {
            addAction(action, for: .primaryActionTriggered)
            setTitle(action.title, for: [])
            setImage(action.image, for: [])
        }
    }

    public var configuration: UIButton.Configuration? {
        get { return _associated(&buttonConfigurationKey, UIButton.Configuration.self) }
        set {
            _associate(&buttonConfigurationKey, newValue)
            guard let configuration = newValue else {
                return
            }
            setTitle(configuration.title, for: [])
            setImage(configuration.image, for: [])
            setTitleColor(configuration.resolvedForeground, for: [])
            backgroundColor = configuration.resolvedBackground
            layer.cornerRadius = configuration.cornerStyle == .capsule
                ? bounds.height / 2 : configuration.background.cornerRadius
        }
    }
}

extension UIButton.Configuration: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UIButtonConfiguration {
        let object = __UIButtonConfiguration()
        object.darlingValue = _UIBox(self)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UIButtonConfiguration, result: inout UIButton.Configuration?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UIButtonConfiguration, result: inout UIButton.Configuration?) -> Bool {
        result = (input.darlingValue as? _UIBox<UIButton.Configuration>)?.value
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ config: __UIButtonConfiguration?) -> UIButton.Configuration {
        return (config?.darlingValue as? _UIBox<UIButton.Configuration>)?.value ?? .plain()
    }
}
