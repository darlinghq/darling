// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// View controllers and presentation, which work as in any program.

import Foundation
import PodcastsUIShims
import UIKit

extension UIResponder {
	public var firstViewInResponderChain: UIView? {
		var responder: UIResponder? = self
		while let current = responder {
			if let view = current as? UIView { return view }
			responder = current.next
		}
		return nil
	}
}

extension UITraitCollection {
	public var interfaceIdiomIsMac: Bool { userInterfaceIdiom == .mac }

	public static var interfaceIdiomIsMac: Bool { true }
}

public enum ViewControllerContainment {
	/// Without a frame the child fills the parent's view.
	public static func add(_ child: UIViewController?, to parent: UIViewController, frame: CGRect?) {
		guard let child = child else { return }
		parent.addChild(child)
		child.view.frame = frame ?? parent.view.bounds
		parent.view.addSubview(child.view)
		child.didMove(toParent: parent)
	}

	public static func remove(_ child: UIViewController?) {
		guard let child = child else { return }
		child.willMove(toParent: nil)
		child.view.removeFromSuperview()
		child.removeFromParent()
	}
}

extension UIViewController {
	public func addAndConstrainChild(_ child: UIViewController, useLayoutMargins: Bool) {
		addChild(child)
		let childView: UIView = child.view
		childView.translatesAutoresizingMaskIntoConstraints = false
		view.addSubview(childView)
		let margins = view.layoutMarginsGuide
		NSLayoutConstraint.activate([
			childView.leadingAnchor.constraint(equalTo: useLayoutMargins ? margins.leadingAnchor : view.leadingAnchor),
			childView.trailingAnchor.constraint(equalTo: useLayoutMargins ? margins.trailingAnchor : view.trailingAnchor),
			childView.topAnchor.constraint(equalTo: useLayoutMargins ? margins.topAnchor : view.topAnchor),
			childView.bottomAnchor.constraint(equalTo: useLayoutMargins ? margins.bottomAnchor : view.bottomAnchor),
		])
		child.didMove(toParent: self)
	}
}

public struct PresentationSource {
	private let view: UIView?
	public let viewController: UIViewController?

	public init(view: UIView?) {
		self.view = view
		var responder: UIResponder? = view
		while let current = responder, !(current is UIViewController) {
			responder = current.next
		}
		viewController = responder as? UIViewController
	}

	private init(viewController: UIViewController?) {
		view = nil
		self.viewController = viewController
	}

	public var popoverSource: Any? { view }

	public static var topmostPresentationSource: PresentationSource {
		var controller = UIApplication.shared.keyWindow?.rootViewController
		while let presented = controller?.presented {
			controller = presented
		}
		return PresentationSource(viewController: controller)
	}

	// Without a view controller nothing is presented and the completion is not called.
	public func present(
		_ presented: UIViewController, wantsAutomaticModalPresentationStyle: Bool,
		permittedArrowDirections: UIPopoverArrowDirection, animated: Bool, completion: (() -> Void)?
	) {
		guard let presenter = viewController else { return }
		if wantsAutomaticModalPresentationStyle {
			presented.modalPresentationStyle = .automatic
		}
		if let popover = presented.popoverPresentationController {
			popover.sourceView = view ?? presenter.view
			popover.sourceRect = (view ?? presenter.view).bounds
			popover.permittedArrowDirections = permittedArrowDirections
		}
		presenter.present(presented, animated: animated, completion: completion)
	}
}

public final class ModalSheet {
	// NSObject is a guess, as for ForegroundSessionPreconnecter.
	public class Action: NSObject {
		public enum ActionType {
			case primary
		}

		let text: String
		let type: ActionType
		let handler: ((ModalSheet) -> Void)?

		public init(title: String, type: ActionType, handler: ((ModalSheet) -> Void)?) {
			text = title
			self.type = type
			self.handler = handler
			super.init()
		}
	}

	// There is no sheet on screen to dismiss.
	public static var dismissHandler: (ModalSheet) -> Void {
		{ _ in logStub("ModalSheet.dismissHandler") }
	}
}

// UIViewController is a guess from the names. The content is shown; no buttons are made for the actions.
public class ModalSheetWrapper: UIViewController {
	private let content: UIViewController

	public init(contentViewController: UIViewController, actions: [ModalSheet.Action], height: CGFloat) {
		content = contentViewController
		super.init(nibName: nil, bundle: nil)
		preferredContentSize = CGSize(width: 0, height: height)
		if !actions.isEmpty {
			logStub("ModalSheetWrapper actions")
		}
	}

	public required init?(coder: NSCoder) {
		return nil
	}

	public override func viewDidLoad() {
		super.viewDidLoad()
		addAndConstrainChild(content, useLayoutMargins: false)
	}
}

public class Theme {
	public static var backgroundColor: UIColor { .systemBackground }
}
