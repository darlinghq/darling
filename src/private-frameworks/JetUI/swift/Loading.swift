// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetEngine

// Shown while a page loads: a spinner and, if given, a text below it.
open class JULoadingViewController: NSViewController {
    public struct PresentationContext {
        public static var placeholder: PresentationContext { PresentationContext() }
    }

    private final let label: String?
    private final let pageRenderMetrics: PageRenderMetricsPresenter?

    public init(label: String?, presentationContext: PresentationContext,
                pageRenderMetrics: PageRenderMetricsPresenter?) {
        self.label = label
        self.pageRenderMetrics = pageRenderMetrics
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }

    open override func loadView() {
        let root = NSView(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
        let spinner = NSProgressIndicator(frame: NSRect(x: 184, y: 150, width: 32, height: 32))
        spinner.style = .spinning
        spinner.autoresizingMask = [.minXMargin, .maxXMargin, .minYMargin, .maxYMargin]
        spinner.startAnimation(nil)
        root.addSubview(spinner)
        if let label {
            let field = NSTextField(frame: NSRect(x: 20, y: 114, width: 360, height: 24))
            field.stringValue = label
            field.isEditable = false
            field.isBordered = false
            field.drawsBackground = false
            field.alignment = .center
            field.autoresizingMask = [.width, .minYMargin, .maxYMargin]
            root.addSubview(field)
        }
        view = root
    }

    open override func viewDidAppear() {
        super.viewDidAppear()
        pageRenderMetrics?.viewDidAppear()
    }

    open override func viewWillDisappear() {
        super.viewWillDisappear()
        pageRenderMetrics?.viewWillDisappear(forReason: .inferred(for: self))
    }
}

extension ViewWillDisappearReason {
    // Nothing tells one reason from another. JetEngine's type has no contents and no public initializer.
    public static func inferred(for viewController: NSViewController) -> ViewWillDisappearReason {
        precondition(MemoryLayout<ViewWillDisappearReason>.size == 0)
        let reason = UnsafeMutablePointer<ViewWillDisappearReason>.allocate(capacity: 1)
        defer { reason.deallocate() }
        return reason.move()
    }
}

extension NSView {
    // JetEngine keeps nothing about automation, so there is nothing to attach.
    public func setAutomationSemantics(_ semantics: AutomationSemantics) {}
}
