// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

// A view controller that tells its subclass when the traits of its view change.
open class JetTraitsViewController: NSViewController {
    private var lastTraits: JUTraitCollection?
    private var observesResizes = false
    // The name AppKit posts, spelled out: Darling and the SDK give the constant different Swift names.
    private static let windowResized = NSNotification.Name("NSWindowDidResizeNotification")

    @objc open var traitCollection: JUTraitCollection {
        if isViewLoaded { return view.traitCollection }
        return JUTraitCollection(traitsFrom: [
            JUTraitCollection(layoutDirection: .leftToRight),
            JUTraitCollection(horizontalSizeClass: .regular),
        ])
    }

    open func traitCollectionDidChange(_ previousTraitCollection: JUTraitCollection?) {}

    open override func viewDidLayout() {
        super.viewDidLayout()
        compareTraits()
    }

    // The size class is the window's, which changes without a layout of this view.
    open override func viewDidAppear() {
        super.viewDidAppear()
        compareTraits()
    }

    deinit {
        NotificationCenter.default.removeObserver(self, name: Self.windowResized, object: nil)
    }

    // A selector of our own: a subclass that is a window delegate has its own windowDidResize:.
    @objc(ju_windowResized:) private func observedWindowResized(_ notification: NSNotification) {
        guard isViewLoaded, let window = view.window, (notification.object as? NSWindow) === window else { return }
        compareTraits()
    }

    private func compareTraits() {
        if !observesResizes {
            observesResizes = true
            NotificationCenter.default.addObserver(self, selector: #selector(observedWindowResized(_:)),
                                                   name: Self.windowResized, object: nil)
        }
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
            let button = NSButton(frame: .zero)
            button.title = "Retry"
            button.bezelStyle = .rounded
            button.target = self
            button.action = #selector(retryRequested(_:))
            parts.append(button)
        }
        // From the middle of the view downwards, in a view that is not flipped.
        for (index, part) in parts.enumerated() {
            part.frame = NSRect(x: 20, y: 170 - CGFloat(index) * 32, width: 360, height: 24)
            part.autoresizingMask = [.width, .minYMargin, .maxYMargin]
            root.addSubview(part)
        }
        view = root
    }

    @objc private func retryRequested(_ sender: Any?) {
        retry?()
    }
}
