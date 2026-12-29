// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The configuration of the view that stands in for missing content. The values, their defaults and the view are those
// of the Objective-C class, which this translates to and from.

import Foundation
import ObjectiveC

public struct UIContentUnavailableConfiguration: UIContentConfiguration, Hashable {
    public enum Alignment: Hashable {
        case center, natural
    }

    public struct ImageProperties: Hashable {
        public var preferredSymbolConfiguration: UIImage.SymbolConfiguration?
        public var tintColor: UIColor?
        public var cornerRadius: CGFloat
        public var maximumSize: CGSize
        public var accessibilityIgnoresInvertColors: Bool

        init(_ object: __UIContentUnavailableImageProperties) {
            preferredSymbolConfiguration = object.preferredSymbolConfiguration
            tintColor = object.tintColor
            cornerRadius = object.cornerRadius
            maximumSize = object.maximumSize
            accessibilityIgnoresInvertColors = object.accessibilityIgnoresInvertColors
        }

        func apply(to object: __UIContentUnavailableImageProperties) {
            object.preferredSymbolConfiguration = preferredSymbolConfiguration
            object.tintColor = tintColor
            object.cornerRadius = cornerRadius
            object.maximumSize = maximumSize
            object.accessibilityIgnoresInvertColors = accessibilityIgnoresInvertColors
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(tintColor)
            hasher.combine(cornerRadius)
        }
    }

    public struct TextProperties: Hashable {
        public var font: UIFont
        public var color: UIColor
        public var lineBreakMode: NSLineBreakMode
        public var numberOfLines: Int
        public var adjustsFontSizeToFitWidth: Bool
        public var minimumScaleFactor: CGFloat
        public var allowsDefaultTighteningForTruncation: Bool

        init(_ object: __UIContentUnavailableTextProperties) {
            font = object.font
            color = object.color
            lineBreakMode = object.lineBreakMode
            numberOfLines = object.numberOfLines
            adjustsFontSizeToFitWidth = object.adjustsFontSizeToFitWidth
            minimumScaleFactor = object.minimumScaleFactor
            allowsDefaultTighteningForTruncation = object.allowsDefaultTighteningForTruncation
        }

        func apply(to object: __UIContentUnavailableTextProperties) {
            object.font = font
            object.color = color
            object.lineBreakMode = lineBreakMode
            object.numberOfLines = numberOfLines
            object.adjustsFontSizeToFitWidth = adjustsFontSizeToFitWidth
            object.minimumScaleFactor = minimumScaleFactor
            object.allowsDefaultTighteningForTruncation = allowsDefaultTighteningForTruncation
        }
    }

    public struct ButtonProperties: Hashable {
        public var primaryAction: UIAction?
        public var menu: UIMenu?
        public var isEnabled: Bool
        public var role: UIButtonRole

        init(_ object: __UIContentUnavailableButtonProperties) {
            primaryAction = object.primaryAction
            menu = object.menu
            isEnabled = object.isEnabled
            role = object.role
        }

        func apply(to object: __UIContentUnavailableButtonProperties) {
            object.primaryAction = primaryAction
            object.menu = menu
            object.isEnabled = isEnabled
            object.role = role
        }
    }

    private let kind: Int // darlingKind

    public var image: UIImage?
    public var imageProperties: ImageProperties
    public var text: String?
    public var attributedText: NSAttributedString?
    public var textProperties: TextProperties
    public var secondaryText: String?
    public var secondaryAttributedText: NSAttributedString?
    public var secondaryTextProperties: TextProperties
    public var button: UIButton.Configuration
    public var buttonProperties: ButtonProperties
    public var secondaryButton: UIButton.Configuration
    public var secondaryButtonProperties: ButtonProperties
    public var alignment: Alignment
    public var axesPreservingSuperviewLayoutMargins: UIAxis
    public var directionalLayoutMargins: NSDirectionalEdgeInsets
    public var imageToTextPadding: CGFloat
    public var textToSecondaryTextPadding: CGFloat
    public var textToButtonPadding: CGFloat
    public var buttonToSecondaryButtonPadding: CGFloat
    public var background: UIBackgroundConfiguration

    init(_ object: __UIContentUnavailableConfiguration) {
        self.init(properties: object)
        // The original value has more, but Objective-C code may have changed the object since.
        if let value = (object.darlingValue as? _UIBox<UIContentUnavailableConfiguration>)?.value,
           UIContentUnavailableConfiguration(properties: value._objc) == self {
            self = value
        }
    }

    private init(properties object: __UIContentUnavailableConfiguration) {
        kind = object.darlingKind
        image = object.image
        imageProperties = ImageProperties(object.imageProperties)
        text = object.text
        attributedText = object.attributedText
        textProperties = TextProperties(object.textProperties)
        secondaryText = object.secondaryText
        secondaryAttributedText = object.secondaryAttributedText
        secondaryTextProperties = TextProperties(object.secondaryTextProperties)
        button = ._unconditionallyBridgeFromObjectiveC(object.button)
        buttonProperties = ButtonProperties(object.buttonProperties)
        secondaryButton = ._unconditionallyBridgeFromObjectiveC(object.secondaryButton)
        secondaryButtonProperties = ButtonProperties(object.secondaryButtonProperties)
        alignment = object.alignment == .natural ? .natural : .center
        axesPreservingSuperviewLayoutMargins = object.axesPreservingSuperviewLayoutMargins
        directionalLayoutMargins = object.directionalLayoutMargins
        imageToTextPadding = object.imageToTextPadding
        textToSecondaryTextPadding = object.textToSecondaryTextPadding
        textToButtonPadding = object.textToButtonPadding
        buttonToSecondaryButtonPadding = object.buttonToSecondaryButtonPadding
        background = UIBackgroundConfiguration(object.background)
    }

    public static func empty() -> UIContentUnavailableConfiguration { return .init(.empty()) }
    public static func loading() -> UIContentUnavailableConfiguration { return .init(.loading()) }
    public static func search() -> UIContentUnavailableConfiguration { return .init(.search()) }

    var _objc: __UIContentUnavailableConfiguration {
        let object: __UIContentUnavailableConfiguration = kind == 1 ? .loading() : (kind == 2 ? .search() : .empty())
        object.darlingValue = _UIBox(self)
        object.image = image
        imageProperties.apply(to: object.imageProperties)
        object.text = text
        object.attributedText = attributedText
        textProperties.apply(to: object.textProperties)
        object.secondaryText = secondaryText
        object.secondaryAttributedText = secondaryAttributedText
        secondaryTextProperties.apply(to: object.secondaryTextProperties)
        object.button = button._bridgeToObjectiveC()
        buttonProperties.apply(to: object.buttonProperties)
        object.secondaryButton = secondaryButton._bridgeToObjectiveC()
        secondaryButtonProperties.apply(to: object.secondaryButtonProperties)
        object.alignment = alignment == .natural ? .natural : .center
        object.axesPreservingSuperviewLayoutMargins = axesPreservingSuperviewLayoutMargins
        object.directionalLayoutMargins = directionalLayoutMargins
        object.imageToTextPadding = imageToTextPadding
        object.textToSecondaryTextPadding = textToSecondaryTextPadding
        object.textToButtonPadding = textToButtonPadding
        object.buttonToSecondaryButtonPadding = buttonToSecondaryButtonPadding
        object.background = background._objc
        return object
    }

    public func makeContentView() -> any UIView & UIContentView {
        return UIContentUnavailableView(configuration: self)
    }

    public func updated(for state: any UIConfigurationState) -> UIContentUnavailableConfiguration {
        return self
    }

    public static func == (a: UIContentUnavailableConfiguration, b: UIContentUnavailableConfiguration) -> Bool {
        return a.kind == b.kind
            && a.image == b.image
            && a.imageProperties == b.imageProperties
            && a.text == b.text
            && a.attributedText == b.attributedText
            && a.textProperties == b.textProperties
            && a.secondaryText == b.secondaryText
            && a.secondaryAttributedText == b.secondaryAttributedText
            && a.secondaryTextProperties == b.secondaryTextProperties
            && a.button == b.button
            && a.buttonProperties == b.buttonProperties
            && a.secondaryButton == b.secondaryButton
            && a.secondaryButtonProperties == b.secondaryButtonProperties
            && a.alignment == b.alignment
            && a.axesPreservingSuperviewLayoutMargins == b.axesPreservingSuperviewLayoutMargins
            && a.directionalLayoutMargins == b.directionalLayoutMargins
            && a.imageToTextPadding == b.imageToTextPadding
            && a.textToSecondaryTextPadding == b.textToSecondaryTextPadding
            && a.textToButtonPadding == b.textToButtonPadding
            && a.buttonToSecondaryButtonPadding == b.buttonToSecondaryButtonPadding
            && a.background == b.background
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(image)
        hasher.combine(text)
        hasher.combine(attributedText)
        hasher.combine(secondaryText)
        hasher.combine(secondaryAttributedText)
        hasher.combine(button)
        hasher.combine(secondaryButton)
    }
}

extension UIContentUnavailableConfiguration: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UIContentUnavailableConfiguration { return _objc }

    public static func _forceBridgeFromObjectiveC(_ input: __UIContentUnavailableConfiguration, result: inout UIContentUnavailableConfiguration?) {
        result = .init(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UIContentUnavailableConfiguration, result: inout UIContentUnavailableConfiguration?) -> Bool {
        result = .init(input)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ object: __UIContentUnavailableConfiguration?) -> UIContentUnavailableConfiguration {
        return object.map { .init($0) } ?? .empty()
    }
}

extension UIContentUnavailableConfiguration: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { return "UIContentUnavailableConfiguration(text: \(text ?? ""))" }
    public var debugDescription: String { return description }
    public var customMirror: Mirror {
        return Mirror(self, children: ["text": text as Any, "secondaryText": secondaryText as Any, "image": image as Any])
    }
}

public struct UIContentUnavailableConfigurationState: UIConfigurationState, Hashable {
    public var traitCollection: UITraitCollection
    public var searchText: String?
    private var custom: [UIConfigurationStateCustomKey: AnyHashable] = [:]

    public subscript(key: UIConfigurationStateCustomKey) -> AnyHashable? {
        get { return custom[key] }
        set { custom[key] = newValue }
    }

    public init(traitCollection: UITraitCollection) {
        self.traitCollection = traitCollection
    }
}

private var customStatesKey: UInt8 = 0

extension UIContentUnavailableConfigurationState: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UIContentUnavailableConfigurationState {
        let object = __UIContentUnavailableConfigurationState(traitCollection: traitCollection)
        object.searchText = searchText
        object._associate(&customStatesKey, custom)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UIContentUnavailableConfigurationState, result: inout UIContentUnavailableConfigurationState?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UIContentUnavailableConfigurationState, result: inout UIContentUnavailableConfigurationState?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(input)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ state: __UIContentUnavailableConfigurationState?) -> UIContentUnavailableConfigurationState {
        var result = UIContentUnavailableConfigurationState(traitCollection: state?.traitCollection ?? UITraitCollection())
        result.searchText = state?.searchText
        result.custom = state?._associated(&customStatesKey) ?? [:]
        return result
    }
}

extension UIContentUnavailableView: UIContentView {
    public func supports(_ configuration: any UIContentConfiguration) -> Bool {
        return configuration is UIContentUnavailableConfiguration
    }

    public var configuration: any UIContentConfiguration {
        get { return UIContentUnavailableConfiguration(__configuration) }
        set {
            if let value = newValue as? UIContentUnavailableConfiguration {
                __configuration = value._objc
            }
        }
    }

    public convenience init(configuration: UIContentUnavailableConfiguration) {
        self.init(__configuration: configuration._objc)
    }
}

// Carries any other content configuration through the Objective-C property, which asks it for its view.
private final class ConfigurationBox: NSObject, NSCopying {
    let configuration: any UIContentConfiguration
    init(_ configuration: any UIContentConfiguration) { self.configuration = configuration }
    func copy(with zone: NSZone?) -> Any { return self }
    @objc func makeContentView() -> UIView { return configuration.makeContentView() }
}

extension UIViewController {
    public var contentUnavailableConfiguration: (any UIContentConfiguration)? {
        get {
            switch __contentUnavailableConfiguration {
            case let object as __UIContentUnavailableConfiguration: return UIContentUnavailableConfiguration(object)
            case let box as ConfigurationBox: return box.configuration
            default: return nil
            }
        }
        set {
            if let value = newValue as? UIContentUnavailableConfiguration {
                __contentUnavailableConfiguration = value._objc
            } else {
                __contentUnavailableConfiguration = newValue.map { ConfigurationBox($0) }
            }
        }
    }
}
