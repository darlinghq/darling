// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Foundation
import JetUIShims

// The runtime shows a class-bound protocol without a witness table, which is an Objective-C protocol.
@objc public protocol JetTraitEnvironment {
    var traitCollection: JUTraitCollection { get }
}

extension NSView: JetTraitEnvironment {}
extension NSWindow: JetTraitEnvironment {}

// Open, so that the initializing entry point that applications call is exported.
open class TraitEnvironmentPlaceholder: JetTraitEnvironment {
    public final let traitCollection: JUTraitCollection

    public init(traitCollection: JUTraitCollection) {
        self.traitCollection = traitCollection
    }

    public convenience init(_ collections: JUTraitCollection...) {
        self.init(traitCollection: JUTraitCollection(traitsFrom: collections))
    }
}

extension JUTraitCollection {
    public var isSizeClassCompact: Bool { horizontalSizeClass == .compact }
    public var isSizeClassRegular: Bool { horizontalSizeClass == .regular }
    public var prefersRightToLeftLayouts: Bool { layoutDirection == .rightToLeft }
    public var prefersAccessibilityLayouts: Bool {
        JUContentSizeCategoryIsAccessibilityCategory(preferredContentSizeCategory)
    }
}

public final class JUContentSizeCategoryPreference {
    public let preferredContentSizeCategory: JUContentSizeCategory

    init(_ category: JUContentSizeCategory) {
        preferredContentSizeCategory = category
    }

    // macOS has no content size setting that we could read.
    public static func system() -> JUContentSizeCategoryPreference {
        JUContentSizeCategoryPreference(.large)
    }
}

public final class JUTraitEnvironmentLayoutDirectionPreference {
    public let preferredLayoutDirection: JUTraitEnvironmentLayoutDirection

    init(_ direction: JUTraitEnvironmentLayoutDirection) {
        preferredLayoutDirection = direction
    }

    public static func system() -> JUTraitEnvironmentLayoutDirectionPreference {
        let language = Locale.preferredLanguages.first ?? "en"
        let rightToLeft = NSLocale.characterDirection(forLanguage: language) == .rightToLeft
        return JUTraitEnvironmentLayoutDirectionPreference(rightToLeft ? .rightToLeft : .leftToRight)
    }
}

extension Locale {
    // There is no store account to ask, so the user's own locale stands for the storefront.
    public static var storefront: Locale { Locale.current }
}
