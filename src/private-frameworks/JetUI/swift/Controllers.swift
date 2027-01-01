// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

// A view controller that tells its subclass when the traits of its view change.
open class JetTraitsViewController: NSViewController {
    private var lastTraits: JUTraitCollection?

    open var traitCollection: JUTraitCollection {
        let width = isViewLoaded ? view.bounds.width : 0
        let direction: JUTraitEnvironmentLayoutDirection = isViewLoaded
            && view.userInterfaceLayoutDirection == .rightToLeft ? .rightToLeft : .leftToRight
        // Below 600 points a view counts as compact.
        return JUTraitCollection(traitsFrom: [
            JUTraitCollection(layoutDirection: direction),
            JUTraitCollection(horizontalSizeClass: width > 0 && width < 600 ? .compact : .regular),
        ])
    }

    open func traitCollectionDidChange(_ previousTraitCollection: JUTraitCollection?) {}

    open override func viewDidLayout() {
        super.viewDidLayout()
        let traits = traitCollection
        if let last = lastTraits, last.layoutDirection == traits.layoutDirection,
           last.horizontalSizeClass == traits.horizontalSizeClass,
           last.preferredContentSizeCategory == traits.preferredContentSizeCategory {
            return
        }
        let previous = lastTraits
        lastTraits = traits
        traitCollectionDidChange(previous)
    }
}

// Shown instead of content that could not be loaded: what went wrong and, if possible, a way to try again.
open class JUContentUnavailableViewController: NSViewController {
    public struct PresentationContext {
        public static var placeholder: PresentationContext { PresentationContext() }
    }

    private final let message: String
    private final let retry: (() -> Void)?

    public init(error: any Error, presentationContext: PresentationContext, retry: (() -> Void)?) {
        message = error.localizedDescription
        self.retry = retry
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }

    open override func loadView() {
        let root = NSView(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
        var parts: [NSView] = []
        for text in ["This content could not be loaded.", message] {
            let label = NSTextField(frame: .zero)
            label.stringValue = text
            label.isEditable = false
            label.isBordered = false
            label.drawsBackground = false
            label.alignment = .center
            parts.append(label)
        }
        if retry != nil {
            parts.append(NSButton(title: "Retry", target: self, action: #selector(retryRequested(_:))))
        }
        // From the middle of the view downwards, in a view that is not flipped.
        for (index, part) in parts.enumerated() {
            let row = NSRect(x: 20, y: 170 - CGFloat(index) * 32, width: 360, height: 24)
            if let button = part as? NSButton {
                button.setFrameOrigin(NSPoint(x: (row.midX - button.frame.width / 2).rounded(),
                                              y: (row.midY - button.frame.height / 2).rounded()))
                button.autoresizingMask = [.minXMargin, .maxXMargin, .minYMargin, .maxYMargin]
            } else {
                part.frame = row
                part.autoresizingMask = [.width, .minYMargin, .maxYMargin]
            }
            root.addSubview(part)
        }
        view = root
    }

    @objc private func retryRequested(_ sender: Any?) {
        retry?()
    }
}
