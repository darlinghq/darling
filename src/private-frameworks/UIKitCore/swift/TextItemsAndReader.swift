// Copyright (C) 2026 Darling Developers
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// UIImageReader, UITextItem / UITextItemMenuConfiguration Swift overlays, UITextView.selectedRanges,
// and UIViewController.setContentScrollView(_:).

import CoreGraphics
import Foundation

/// Reads images from disk or data with optional decoding configuration, backed by Objective-C `UIImageReader`.
public struct UIImageReader: Sendable {
    public struct Configuration: Hashable, Sendable {
        public var prefersHighDynamicRange: Bool = false
        public var preparesImagesForDisplay: Bool = false
        public var preferredThumbnailSize: CGSize = .zero
        public var pixelsPerInch: CGFloat = 0

        public init() {}

        fileprivate var objcConfiguration: __UIImageReaderConfiguration {
            let cfg = __UIImageReaderConfiguration()
            cfg.prefersHighDynamicRange = prefersHighDynamicRange
            cfg.preparesImagesForDisplay = preparesImagesForDisplay
            cfg.preferredThumbnailSize = preferredThumbnailSize
            cfg.pixelsPerInch = pixelsPerInch
            return cfg
        }
    }

    public static let `default` = UIImageReader()

    public let configuration: Configuration

    public init(configuration: Configuration = Configuration()) {
        self.configuration = configuration
    }

    private func makeReader() -> __UIImageReader {
        __UIImageReader(configuration: configuration.objcConfiguration)
    }

    public func image(contentsOf url: URL) -> UIImage? {
        makeReader().image(withContentsOfFileURL: url)
    }

    public func image(contentsOf url: URL) async -> UIImage? {
        let reader = makeReader()
        return await withCheckedContinuation { continuation in
            reader.image(withContentsOfFileURL: url) { image in
                continuation.resume(returning: image)
            }
        }
    }
}

extension UITextItem {
    public enum Content {
        case link(URL)
        case textAttachment(NSTextAttachment)
        case tag(String)
    }

    public var content: Content {
        switch contentType {
        case .link:
            return .link(link ?? URL(string: "about:blank")!)
        case .textAttachment:
            return .textAttachment(textAttachment ?? NSTextAttachment())
        case .tag:
            return .tag(tagIdentifier ?? "")
        @unknown default:
            return .tag(tagIdentifier ?? "")
        }
    }
}

extension UITextItemMenuConfiguration {
    public enum Preview {
        case `default`
        case view(UIView)
    }

    public convenience init(preview: Preview?, menu: UIMenu) {
        let objcPreview: UITextItemMenuPreview?
        switch preview {
        case .none:
            objcPreview = nil
        case .some(.default):
            objcPreview = UITextItemMenuPreview.default()
        case .some(.view(let view)):
            objcPreview = UITextItemMenuPreview(view: view)
        }
        self.init(__preview: objcPreview, menu: menu)
    }
}

extension UITextView {
    public var selectedRanges: [NSRange] {
        get { __selectedRanges.map { $0.rangeValue() } }
        set { __selectedRanges = newValue.map { NSValue(range: $0) } }
    }
}

extension UIViewController {
    public func setContentScrollView(_ scrollView: UIScrollView?) {
        setContentScrollView(scrollView, for: .all)
    }
}
