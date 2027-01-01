// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit

extension NSColor {
    // A color that follows the appearance it is drawn in.
    public convenience init(light: NSColor, lightHighContrast: NSColor, dark: NSColor, darkHighContrast: NSColor) {
        self.init(name: nil) { appearance in
            switch appearance.bestMatch(from: [.aqua, .darkAqua, .accessibilityHighContrastAqua,
                                               .accessibilityHighContrastDarkAqua]) {
            case .darkAqua?: return dark
            case .accessibilityHighContrastAqua?: return lightHighContrast
            case .accessibilityHighContrastDarkAqua?: return darkHighContrast
            default: return light
            }
        }
    }
}

extension NSAttributedString {
    // The defaults fill in where the string has no value of its own.
    public convenience init(attributedString: NSAttributedString,
                            defaultAttributes: [NSAttributedString.Key: Any]) {
        let result = NSMutableAttributedString(attributedString: attributedString)
        let whole = NSRange(location: 0, length: result.length)
        for (key, value) in defaultAttributes {
            attributedString.enumerateAttribute(key, in: whole, options: []) { existing, range, _ in
                if existing == nil { result.addAttribute(key, value: value, range: range) }
            }
        }
        self.init(attributedString: result)
    }
}
