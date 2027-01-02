//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

import Foundation

/// What people see for one value: a title, and optionally a subtitle and an image.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct DisplayRepresentation: Equatable, ExpressibleByStringLiteral, Sendable {
    /// The main text.
    public var title: LocalizedStringResource

    /// The text below the title.
    public var subtitle: LocalizedStringResource?

    /// The image next to the text.
    public var image: Image?

    private var otherTitles: [LocalizedStringResource] = []

    /// Other phrases people use for the value.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public var synonyms: [LocalizedStringResource] {
        get { otherTitles }
        set { otherTitles = newValue }
    }

    /// Describes a value.
    public init(title: LocalizedStringResource, subtitle: LocalizedStringResource? = nil, image: Image? = nil) {
        self.title = title
        self.subtitle = subtitle
        self.image = image
    }

    /// Describes a value that has other phrases too.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public init(title: LocalizedStringResource, subtitle: LocalizedStringResource? = nil, image: Image? = nil,
                synonyms: [LocalizedStringResource] = []) {
        self.init(title: title, subtitle: subtitle, image: image)
        otherTitles = synonyms
    }

    /// Describes a value with a title only.
    public init(stringLiteral value: String) {
        self.init(title: LocalizedStringResource(stringLiteral: value))
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension DisplayRepresentation {
    /// The parts of a representation that a caller asks for.
    // Not in the public SDK; the names are those Notes imports.
    // GUESS: that it is an option set, its raw values, and that text stands for the title and subtitle.
    public struct Components: OptionSet, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        /// The title and subtitle.
        public static var text: Components { Components(rawValue: 1) }
        /// The image.
        public static var image: Components { Components(rawValue: 2) }
    }

    /// An image named by its file, its symbol or its data. Nothing is loaded until the image is drawn.
    // GUESS: the documentation says that an image can be encoded, not in which form; this is the synthesized one.
    public struct Image: Codable, Equatable, Sendable {
        /// The shape an image is drawn in.
        @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
        public struct DisplayStyle: Equatable, Sendable {
            let isCircular: Bool

            /// The whole image, in its own aspect ratio.
            public static var `default`: DisplayStyle { DisplayStyle(isCircular: false) }

            /// The image cut to a circle.
            public static var circular: DisplayStyle { DisplayStyle(isCircular: true) }
        }

        // Unchecked, because Darling's Foundation does not declare URL, which is immutable, as Sendable.
        enum Source: Codable, Equatable, @unchecked Sendable {
            case named(String)
            case systemName(String)
            case data(Data)
            case url(URL)
            case sizedURL(URL, width: Double, height: Double)
        }

        let source: Source
        let isTemplate: Bool?
        let isCircular: Bool
        // The archived color and symbol configuration of a system symbol. Their classes belong to UIKit, which this
        // library does not use. They are optional so that images encoded without them can still be decoded.
        let tintColor: Data?
        let symbolConfiguration: Data?

        init(source: Source, isTemplate: Bool?, isCircular: Bool = false, tintColor: Data? = nil,
             symbolConfiguration: Data? = nil) {
            self.source = source
            self.isTemplate = isTemplate
            self.isCircular = isCircular
            self.tintColor = tintColor
            self.symbolConfiguration = symbolConfiguration
        }

        /// A system symbol with an archived color and symbol configuration. Only for the libraries that add the
        /// documented init?(systemName:tintColor:symbolConfiguration:).
        @_spi(Darling)
        public init(systemName name: String, archivedTintColor: Data?, archivedSymbolConfiguration: Data?) {
            self.init(source: .systemName(name), isTemplate: nil, tintColor: archivedTintColor,
                      symbolConfiguration: archivedSymbolConfiguration)
        }

        /// The archived color and symbol configuration that the image was made with.
        @_spi(Darling)
        public var archivedAppearance: (tintColor: Data?, symbolConfiguration: Data?) { (tintColor, symbolConfiguration) }

        /// An image file in the bundle.
        public init(named name: String, isTemplate: Bool? = nil) {
            self.init(source: .named(name), isTemplate: isTemplate)
        }

        /// An image file in the bundle, drawn in the given style.
        @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
        public init(named name: String, isTemplate: Bool? = nil, displayStyle: DisplayStyle) {
            self.init(source: .named(name), isTemplate: isTemplate, isCircular: displayStyle.isCircular)
        }

        /// A system symbol.
        // The documented init?(systemName:tintColor:symbolConfiguration:) for UIKit's types is in _AppIntents_UIKit. The
        // one for AppKit's types is missing.
        public init(systemName name: String, isTemplate: Bool? = nil) {
            self.init(source: .systemName(name), isTemplate: isTemplate)
        }

        /// An image in memory.
        public init(data: Data, isTemplate: Bool? = nil) {
            self.init(source: .data(data), isTemplate: isTemplate)
        }

        /// An image in memory, drawn in the given style.
        @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
        public init(data: Data, isTemplate: Bool? = nil, displayStyle: DisplayStyle) {
            self.init(source: .data(data), isTemplate: isTemplate, isCircular: displayStyle.isCircular)
        }

        /// A local image file.
        public init(url: URL, isTemplate: Bool? = nil) {
            self.init(source: .url(url), isTemplate: isTemplate)
        }

        /// A local image file, drawn in the given style.
        @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
        public init(url: URL, isTemplate: Bool? = nil, displayStyle: DisplayStyle) {
            self.init(source: .url(url), isTemplate: isTemplate, isCircular: displayStyle.isCircular)
        }

        /// A local image file, drawn in the given size.
        public init(url: URL, width: Double, height: Double, isTemplate: Bool? = nil) {
            self.init(source: .sizedURL(url, width: width, height: height), isTemplate: isTemplate)
        }

        /// A local image file, drawn in the given size and style.
        @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
        public init(url: URL, width: Double, height: Double, isTemplate: Bool? = nil, displayStyle: DisplayStyle) {
            self.init(source: .sizedURL(url, width: width, height: height), isTemplate: isTemplate,
                      isCircular: displayStyle.isCircular)
        }
    }
}
