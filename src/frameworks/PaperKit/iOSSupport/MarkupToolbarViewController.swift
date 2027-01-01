// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import UIKit

/// The toolbar next to an editor. It keeps its state, but shows no tools.
public class MarkupToolbarViewController: UIViewController {
	public protocol Delegate: AnyObject {
		func markupToolbarViewControllerSelectedDrawingToolChanged(_ markupToolbarViewController: MarkupToolbarViewController)
		func markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(_ markupToolbarViewController: MarkupToolbarViewController)
	}

	public weak var delegate: Delegate?
	let supportedFeatureSet: FeatureSet
	public var selectedIndirectPointerTouchMode = PaperMarkupViewController.TouchMode.selection {
		didSet {
			if selectedIndirectPointerTouchMode != oldValue { delegate?.markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(self) }
		}
	}

	public init(supportedFeatureSet: FeatureSet) {
		self.supportedFeatureSet = supportedFeatureSet
		super.init(nibName: nil, bundle: nil)
	}

	public required init?(coder: NSCoder) {
		supportedFeatureSet = .latest
		super.init(coder: coder)
	}
}

/// The editor can be the delegate of the toolbar, but it does nothing then: it has no drawing tools and no pointer modes.
extension PaperMarkupViewController: MarkupToolbarViewController.Delegate {
	public func markupToolbarViewControllerSelectedDrawingToolChanged(_ markupToolbarViewController: MarkupToolbarViewController) {
	}

	public func markupToolbarViewControllerSelectedIndirectPointerTouchModeChanged(_ markupToolbarViewController: MarkupToolbarViewController) {
	}
}
