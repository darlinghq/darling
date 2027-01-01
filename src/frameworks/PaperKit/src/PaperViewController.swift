// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Foundation

/// Shows a file. Not part of PaperKit's public API.
///
/// QUIRK: everything that exists, even a folder or an unreadable file, gets a child view controller whose view fills this
/// one; a missing file gets none. A second call adds another child and keeps the first. Evidence: black-box observation of
/// `display(_:readOnly:)` on macOS 26.7.3 (tier 2). Test: tests/src/paperkit_view.swift.
///
/// Darling draws pictures and the first page of a PDF, and hides what an earlier call showed. It has no markup tools, so
/// `readOnly` changes nothing.
open class PaperViewController: NSViewController {
	private var shown: NSView?

	open override func loadView() {
		view = NSView(frame: NSRect(x: 0, y: 0, width: 100, height: 100))
	}

	open func display(_ url: URL, readOnly: Bool) {
		guard FileManager.default.fileExists(atPath: url.path) else { return }

		let imageView = NSImageView(frame: view.bounds)
		imageView.imageScaling = .scaleProportionallyUpOrDown
		imageView.image = (try? Data(contentsOf: url)).flatMap { NSImage(data: $0) }
		imageView.autoresizingMask = [.width, .height]
		let page = NSViewController(nibName: nil, bundle: nil)
		page.view = imageView
		addChild(page)
		view.addSubview(imageView)
		shown?.isHidden = true
		shown = imageView
	}
}
