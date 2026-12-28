// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The parts of the text formatting controller's Swift API that applications link. No formatting interface exists, so
// no change value ever reaches an application.

import Foundation

extension UITextFormattingViewController {
    public struct FormattingDescriptor {
        public var strikethroughPresent = false
        public var _blockquote = UITextFormattingViewControllerFormattingDescriptorAttributeState(rawValue: 0)!

        public init(attributes: [NSAttributedString.Key: Any]) {
            strikethroughPresent = ((attributes[.strikethroughStyle] as? Int) ?? 0) != 0
        }

        // As on macOS, the style of the first character of the range. For a range at the end of the string macOS raises
        // NSRangeException; returning false there is a deliberate difference.
        public init(string: NSAttributedString, range: NSRange) {
            if range.location < string.length {
                let style = string.attribute(.strikethroughStyle, at: range.location, effectiveRange: nil)
                strikethroughPresent = ((style as? Int) ?? 0) != 0
            }
        }

        public func _bridgeToObjectiveC() -> UITextFormattingViewControllerFormattingDescriptor {
            let object = UITextFormattingViewControllerFormattingDescriptor()
            object.strikethroughPresent = strikethroughPresent
            return object
        }
    }

    public enum ChangeValue {
        // Not linked by applications: what a bridged value becomes.
        case undefined
        case bold(Bool)
        case italic(Bool)
        case underline(Bool)
        case strikethrough(Bool)
        case toggleBlockquote(Bool)
        case textList(UITextFormattingViewControllerTextList?)
        case textColor(UIColor)

        public static func _unconditionallyBridgeFromObjectiveC(_ value: UITextFormattingViewControllerChangeValue?) -> ChangeValue {
            return .undefined
        }
    }
}

extension UITextFormattingViewControllerComponent {
    public static func component(_ key: UITextFormattingViewControllerComponentKey,
                                 _ size: UITextFormattingViewControllerComponentSize) -> UITextFormattingViewControllerComponent {
        return UITextFormattingViewControllerComponent(componentKey: key, preferredSize: size)
    }
}

extension UITextFormattingViewControllerComponentGroup {
    public static func group(_ components: [UITextFormattingViewControllerComponent]) -> UITextFormattingViewControllerComponentGroup {
        return UITextFormattingViewControllerComponentGroup(components: components)
    }
}
