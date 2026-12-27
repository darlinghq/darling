// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The editor of PaperKit. It shows a document; Darling has no tools to change it by hand.

import CoreGraphics
import Foundation
import PencilKit
import UIKit

public class PaperMarkupViewController: UIViewController {
	public enum TouchMode: Hashable, Sendable {
		case selection
		case drawing
	}

	public protocol Delegate: AnyObject {
		func paperMarkupViewControllerDidChangeMarkup(_ paperMarkupViewController: PaperMarkupViewController)
		func paperMarkupViewControllerDidChangeSelection(_ paperMarkupViewController: PaperMarkupViewController)
		func paperMarkupViewControllerDidBeginDrawing(_ paperMarkupViewController: PaperMarkupViewController)
		func paperMarkupViewControllerDidChangeContentVisibleFrame(_ paperMarkupViewController: PaperMarkupViewController)
	}

	public weak var delegate: Delegate?
	let supportedFeatureSet: FeatureSet
	public var isEditable = true
	public var directTouchMode = TouchMode.selection
	public weak var rulerHostView: UIView?

	/// The delegate hears of every new document, also when the application sets it.
	public var markup: PaperMarkup? {
		didSet {
			if !isSameDocument(oldValue, markup) {
				corner = .zero
				zoom = 1
			}
			delegate?.paperMarkupViewControllerDidChangeMarkup(self)
			showDocument()
		}
	}

	private func isSameDocument(_ a: PaperMarkup?, _ b: PaperMarkup?) -> Bool {
		guard let a, let b else { return a == nil && b == nil }
		return a.isCopy(of: b)
	}

	/// What is selected: at first nothing, on a page like that of the document. Nothing can be selected by hand.
	///
	/// QUIRK: what is not in the document cannot be selected. The delegate hears of a selection with content nevertheless, and of
	/// the next one without, but not of one without content where there was none. Evidence: black-box observation with the public
	/// API on macOS 26.7.3 (tier 2). Test: tests/src/paperkit_markup.swift.
	public var selectedMarkup: PaperMarkup {
		get { selection?.common(with: markup) ?? PaperMarkup(bounds: markup?.bounds ?? .null) }
		set {
			let hadContent = selectionHadContent
			selectionHadContent = !newValue.contentsRenderFrame.isNull
			selection = newValue.common(with: markup)
			if hadContent || selectionHadContent { delegate?.paperMarkupViewControllerDidChangeSelection(self) }
		}
	}

	private var selection: PaperMarkup?
	/// Of the last selection that the application asked for.
	private var selectionHadContent = false

	public var zoomRange: ClosedRange<CGFloat> = 1...1

	/// A view behind the document, for example a picture. It keeps its frame.
	public var contentView: UIView? {
		didSet {
			if oldValue !== contentView { oldValue?.removeFromSuperview() }
			if let contentView { canvas.insertSubview(contentView, at: 0) }
		}
	}

	private let canvas = Canvas(frame: .zero)
	private let picture = MarkupView(frame: .zero)
	/// The place of the document at the corner of the view, and the zoom.
	private var corner = CGPoint.zero
	private var zoom: CGFloat = 1
	private var reportedFrame: CGRect?

	public init(markup: PaperMarkup?, supportedFeatureSet: FeatureSet) {
		self.supportedFeatureSet = supportedFeatureSet
		self.markup = markup
		super.init(nibName: nil, bundle: nil)
	}

	public required init?(coder: NSCoder) {
		supportedFeatureSet = .latest
		super.init(coder: coder)
	}

	public override func viewDidLoad() {
		super.viewDidLoad()
		view.addSubview(canvas)
		view.addSubview(picture)
		showDocument()
	}

	public override func viewDidLayoutSubviews() {
		super.viewDidLayoutSubviews()
		showDocument()
	}

	/// The bounds of the document, or nil without a document or with bounds that are not finite.
	private var page: CGRect? {
		guard let page = markup?.bounds, page.minX.isFinite, page.minY.isFinite, page.maxX.isFinite, page.maxY.isFinite else { return nil }
		return page
	}

	/// The part of the page that the view shows, counted from the corner of the page.
	///
	/// QUIRK: it stays on the page. In a direction where the page is smaller than the view, the page is in the middle. A new size
	/// of the view keeps the corner and the zoom, and so does a change of the document, even through a copy or its data. Another
	/// document starts at the corner of its page with zoom 1. macOS reports the new part only after a layout, Darling at once.
	/// Evidence: black-box observation with the public API on macOS 26.7.3 (tier 2). Test: tests/src/paperkit_markup.swift.
	public var contentVisibleFrame: CGRect {
		let size = CGSize(width: view.bounds.width / zoom, height: view.bounds.height / zoom)
		guard let page else { return CGRect(origin: .zero, size: size) }
		func place(_ wanted: CGFloat, _ shown: CGFloat, _ length: CGFloat) -> CGFloat {
			shown >= length ? (length - shown) / 2 : min(max(wanted, 0), length - shown)
		}
		return CGRect(x: place(corner.x, size.width, page.width), y: place(corner.y, size.height, page.height), width: size.width, height: size.height)
	}

	/// Shows this part of the document, as large as the range of the zoom allows. It is not animated.
	///
	/// QUIRK: it does nothing before the view is loaded, and an empty rectangle gives the largest zoom. Evidence: black-box
	/// observation with the public API on macOS 26.7.3 (tier 2). Test: tests/src/paperkit_markup.swift.
	public func setContentVisibleFrame(_ frame: CGRect, animated: Bool) {
		guard isViewLoaded, !view.bounds.isEmpty, !frame.origin.x.isNaN, !frame.origin.y.isNaN, frame.width >= 0, frame.height >= 0 else { return }
		let size = view.bounds.size
		let wanted = min(size.width / max(frame.width, 1e-6), size.height / max(frame.height, 1e-6))
		zoom = min(max(wanted, zoomRange.lowerBound), zoomRange.upperBound)
		if !(zoom > 0) || !zoom.isFinite { zoom = 1 }
		corner = CGPoint(x: frame.midX - size.width / zoom / 2, y: frame.midY - size.height / zoom / 2)
		if corner.x.isNaN || corner.y.isNaN { corner = .zero }
		corner = contentVisibleFrame.origin
		showDocument()
	}

	private func showDocument() {
		guard isViewLoaded else { return }
		let frame = contentVisibleFrame
		canvas.transform = CGAffineTransform(scaleX: zoom, y: zoom)
		canvas.center = CGPoint(x: -frame.minX * zoom, y: -frame.minY * zoom)
		picture.frame = view.bounds
		picture.show(markup, from: CGPoint(x: frame.minX + (page?.minX ?? 0), y: frame.minY + (page?.minY ?? 0)), scale: zoom)
		if frame != reportedFrame {
			reportedFrame = frame
			delegate?.paperMarkupViewControllerDidChangeContentVisibleFrame(self)
		}
	}
}

/// Holds the view behind the document, counted from the corner of the page. It has no size, but its content gets touches.
private final class Canvas: UIView {
	override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
		subviews.contains { $0.frame.contains(point) }
	}
}

/// Draws the visible part of a document. It is as large as the view of the editor, however large the content is.
private final class MarkupView: UIView {
	private var markup: PaperMarkup?
	private var origin = CGPoint.zero
	private var scale: CGFloat = 1
	private var drawnSize = CGSize.zero

	override init(frame: CGRect) {
		super.init(frame: frame)
		isOpaque = false
		backgroundColor = nil
		isUserInteractionEnabled = false
	}

	required init?(coder: NSCoder) { nil }

	func show(_ markup: PaperMarkup?, from origin: CGPoint, scale: CGFloat) {
		guard markup != self.markup || origin != self.origin || scale != self.scale || bounds.size != drawnSize else { return }
		self.markup = markup
		self.origin = origin
		self.scale = scale
		drawnSize = bounds.size
		setNeedsDisplay()
	}

	override func draw(_ rect: CGRect) {
		guard let context = UIGraphicsGetCurrentContext()?.takeUnretainedValue(), let markup else { return }
		context.scaleBy(x: scale, y: scale)
		context.translateBy(x: -origin.x, y: -origin.y)
		markup.drawNow(in: context, dark: traitCollection.userInterfaceStyle == .dark)
	}
}
