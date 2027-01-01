/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The Swift API of SharedWithYou: both forms of setDetailViewListContent show their SwiftUI view in the popover, and the
   documented Swift names compile. */

import AppKit
import SharedWithYou
import SwiftUI

final class Probe: NSView {
    static var shown = Set<String>()
    var name = ""
    override func viewDidMoveToWindow() {
        if window != nil { Probe.shown.insert(name) }
    }
}

struct ProbeView: NSViewRepresentable {
    let name: String
    func makeNSView(context: Context) -> Probe {
        let view = Probe(frame: NSRect(x: 0, y: 0, width: 80, height: 20))
        view.name = name
        return view
    }
    func updateNSView(_ view: Probe, context: Context) {}
}

@main
struct Test {
    @MainActor static var failures = 0

    @MainActor static func expect(_ ok: Bool, _ what: String) {
        print(ok ? "ok:" : "FAIL:", what)
        failures += ok ? 0 : 1
    }

    @MainActor static func wait(until condition: () -> Bool) async -> Bool {
        let limit = Date(timeIntervalSinceNow: 5)
        while !condition() && limit.timeIntervalSinceNow > 0 {
            try? await Task.sleep(nanoseconds: 50_000_000)
        }
        return condition()
    }

    @MainActor static func shows(_ name: String, _ setContent: (SWCollaborationView) -> Void) async -> Bool {
        let window = NSWindow(contentRect: NSRect(x: 200, y: 200, width: 400, height: 300), styleMask: .titled, backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        let view = SWCollaborationView(itemProvider: NSItemProvider())
        setContent(view)
        view.frame = NSRect(x: 150, y: 100, width: 60, height: 30)
        window.contentView?.addSubview(view)
        window.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
        _ = await wait { false }
        let item = view.menuFormRepresentation
        let action: Selector? = item.action
        if let action { _ = NSApp.sendAction(action, to: item.target, from: item) }
        let shown = await wait { Probe.shown.contains(name) }
        view.dismissPopover(nil)
        window.orderOut(nil)
        return shown
    }

    @MainActor static func main() {
        setvbuf(stdout, nil, _IONBF, 0)
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        Task { @MainActor in await test() }
        app.run()
    }

    @MainActor static func test() async {
        expect(await shows("value") { $0.setDetailViewListContent(ProbeView(name: "value")) }, "setDetailViewListContent(_:) with a view")
        expect(await shows("builder") { $0.setDetailViewListContent { ProbeView(name: "builder") } }, "setDetailViewListContent(_:) with a view builder")

        let attribution = SWAttributionView()
        attribution.displayContext = .detail
        attribution.horizontalAlignment = .leading
        attribution.backgroundStyle = .material
        expect(attribution.displayContext == SWAttributionView.DisplayContext.detail
            && attribution.horizontalAlignment == SWAttributionView.HorizontalAlignment.leading
            && attribution.backgroundStyle == SWAttributionView.BackgroundStyle.material, "SWAttributionView styles")
        print(failures == 0 ? "PASS" : "FAIL")
        exit(failures == 0 ? 0 : 1)
    }

    /* Only compiled */
    static func names(_ center: SWHighlightCenter, _ url: URL) async throws {
        center.getHighlightFor(url) { _, _ in }
        center.getCollaborationHighlight(for: url) { _, _ in }
        _ = try await center.highlight(for: url)
        _ = try await center.collaborationHighlight(for: url)
    }
}
