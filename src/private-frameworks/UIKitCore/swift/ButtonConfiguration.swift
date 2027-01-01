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
        public var symbolContentTransition: UISymbolContentTransition?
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
            background.backgroundColor = nil // the style's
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
                && a.attributedTitle == b.attributedTitle
                && a.attributedSubtitle == b.attributedSubtitle
                && a.titleLineBreakMode == b.titleLineBreakMode
                && a.subtitleLineBreakMode == b.subtitleLineBreakMode
                && a.preferredSymbolConfigurationForImage == b.preferredSymbolConfigurationForImage
                && a.symbolContentTransition == b.symbolContentTransition
                && a.indicator == b.indicator
                && a.automaticallyUpdateForSelection == b.automaticallyUpdateForSelection
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(kind)
            hasher.combine(background)
            hasher.combine(cornerStyle)
            hasher.combine(buttonSize)
            hasher.combine(title)
            hasher.combine(subtitle)
            hasher.combine(image)
            hasher.combine(symbolContentTransition)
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
        public static func _clearGlass() -> Configuration { return clearGlass() }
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
        let object: __UIButtonConfiguration
        switch kind {
        case .plain: object = .plain()
        case .tinted: object = .tinted()
        case .gray: object = .gray()
        case .filled: object = .filled()
        case .glass: object = .glass()
        case .prominentGlass: object = .prominentGlass()
        case .clearGlass: object = .clearGlass()
        case .prominentClearGlass: object = .prominentClearGlass()
        }
        object.background = background._objc
        switch cornerStyle {
        case .fixed: object.cornerStyle = .fixed
        case .dynamic: object.cornerStyle = .dynamic
        case .small: object.cornerStyle = .small
        case .medium: object.cornerStyle = .medium
        case .large: object.cornerStyle = .large
        case .capsule: object.cornerStyle = .capsule
        }
        switch buttonSize { // before the insets, which it sets
        case .mini: object.buttonSize = .mini
        case .small: object.buttonSize = .small
        case .medium: object.buttonSize = .medium
        case .large: object.buttonSize = .large
        }
        switch titleAlignment {
        case .automatic: object.titleAlignment = .automatic
        case .leading: object.titleAlignment = .leading
        case .center: object.titleAlignment = .center
        case .trailing: object.titleAlignment = .trailing
        }
        switch indicator {
        case .automatic: object.indicator = .automatic
        case .none: object.indicator = .none
        case .popup: object.indicator = .popup
        }
        object.contentInsets = contentInsets
        object.title = title
        object.attributedTitle = attributedTitle.map { NSAttributedString($0) }
        object.titleLineBreakMode = titleLineBreakMode
        object.subtitle = subtitle
        object.attributedSubtitle = attributedSubtitle.map { NSAttributedString($0) }
        object.subtitleLineBreakMode = subtitleLineBreakMode
        object.image = image
        object.imageColorTransformer = Self.block(imageColorTransformer)
        object.activityIndicatorColorTransformer = Self.block(activityIndicatorColorTransformer)
        object.indicatorColorTransformer = Self.block(indicatorColorTransformer)
        object.preferredSymbolConfigurationForImage = preferredSymbolConfigurationForImage
        object.symbolContentTransition = symbolContentTransition
        object.imagePlacement = imagePlacement
        object.imagePadding = imagePadding
        object.titlePadding = titlePadding
        object.baseForegroundColor = baseForegroundColor
        object.baseBackgroundColor = baseBackgroundColor
        object.showsActivityIndicator = showsActivityIndicator
        object.automaticallyUpdateForSelection = automaticallyUpdateForSelection
        object.darlingValue = _UIBox(self)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UIButtonConfiguration, result: inout UIButton.Configuration?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UIButtonConfiguration, result: inout UIButton.Configuration?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(input)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ config: __UIButtonConfiguration?) -> UIButton.Configuration {
        guard let config = config else {
            return .plain()
        }
        let current = UIButton.Configuration(config)
        // The original value has more, but Objective-C code may have changed the object since.
        if let value = (config.darlingValue as? _UIBox<UIButton.Configuration>)?.value,
           UIButton.Configuration(value._bridgeToObjectiveC()) == current {
            return value
        }
        return current
    }

    private static func block(_ transformer: UIConfigurationColorTransformer?) -> ((UIColor?) -> UIColor)? {
        return transformer.map { transformer in { transformer($0!) } }
    }

    // From the object's own properties. Text attribute transformers are not translated.
    private init(_ object: __UIButtonConfiguration) {
        let kinds: [Kind] = [.plain, .gray, .tinted, .filled, .glass, .prominentGlass, .clearGlass]
        self.init(kind: kinds.indices.contains(object.darlingStyle) ? kinds[object.darlingStyle] : .plain)
        background = UIBackgroundConfiguration(object.background)
        if background.backgroundColor == .clear {
            background.backgroundColor = nil // the style's
        }
        switch object.cornerStyle {
        case .fixed: cornerStyle = .fixed
        case .small: cornerStyle = .small
        case .medium: cornerStyle = .medium
        case .large: cornerStyle = .large
        case .capsule: cornerStyle = .capsule
        default: cornerStyle = .dynamic
        }
        switch object.buttonSize {
        case .mini: buttonSize = .mini
        case .small: buttonSize = .small
        case .large: buttonSize = .large
        default: buttonSize = .medium
        }
        switch object.titleAlignment {
        case .leading: titleAlignment = .leading
        case .center: titleAlignment = .center
        case .trailing: titleAlignment = .trailing
        default: titleAlignment = .automatic
        }
        switch object.indicator {
        case .none: indicator = .none
        case .popup: indicator = .popup
        default: indicator = .automatic
        }
        contentInsets = object.contentInsets
        title = object.title
        if let text = object.attributedTitle {
            attributedTitle = AttributedString(text)
        }
        titleLineBreakMode = object.titleLineBreakMode
        subtitle = object.subtitle
        if let text = object.attributedSubtitle {
            attributedSubtitle = AttributedString(text)
        }
        subtitleLineBreakMode = object.subtitleLineBreakMode
        image = object.image
        imageColorTransformer = object.imageColorTransformer.map { UIConfigurationColorTransformer($0) }
        activityIndicatorColorTransformer = object.activityIndicatorColorTransformer.map { UIConfigurationColorTransformer($0) }
        indicatorColorTransformer = object.indicatorColorTransformer.map { UIConfigurationColorTransformer($0) }
        preferredSymbolConfigurationForImage = object.preferredSymbolConfigurationForImage
        symbolContentTransition = object.symbolContentTransition
        imagePlacement = object.imagePlacement
        imagePadding = object.imagePadding
        titlePadding = object.titlePadding
        baseForegroundColor = object.baseForegroundColor
        baseBackgroundColor = object.baseBackgroundColor
        showsActivityIndicator = object.showsActivityIndicator
        automaticallyUpdateForSelection = object.automaticallyUpdateForSelection
    }
}
