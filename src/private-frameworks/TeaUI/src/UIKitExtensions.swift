// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit, CoreGraphics, and Foundation extensions imported from TeaUI.
// Behavior beyond the imported signatures is marked GUESS.

import CoreGraphics
import Foundation
import ObjectiveC
import UIKit

extension UITableView {
	// GUESS: default identifier falls back to the cell type's name.
	public func register<T: UITableViewCell>(cell: T.Type, name: String? = nil) {
		register(cell, forCellReuseIdentifier: name ?? String(describing: cell))
	}

	public func dequeue<T: UITableViewCell>(cell: T.Type, at indexPath: IndexPath, name: String? = nil) -> T {
		let identifier = name ?? String(describing: cell)
		if let reused = dequeueReusableCell(withIdentifier: identifier, for: indexPath) as? T {
			return reused
		}
		return T(style: .default, reuseIdentifier: identifier)
	}
}

extension UIRectCorner {
	public var isEmpty: Bool {
		rawValue == 0
	}
}

extension UIViewController {
	public var topPresentedViewController: UIViewController {
		var current = self
		while let next = current.presented {
			current = next
		}
		return current
	}
}

extension NSNotification.Name {
	// GUESS: notification names use their symbol names; nothing posts them here.
	public static var appDidLoseFrontmost: NSNotification.Name {
		NSNotification.Name(rawValue: "TeaUI.appDidLoseFrontmost")
	}

	public static var appDidBecomeFrontmost: NSNotification.Name {
		NSNotification.Name(rawValue: "TeaUI.appDidBecomeFrontmost")
	}
}

extension UIInterfaceOrientation {
	// GUESS: human-readable orientation names.
	public var description: String {
		switch self {
		case .unknown: return "unknown"
		case .portrait: return "portrait"
		case .portraitUpsideDown: return "portraitUpsideDown"
		case .landscapeLeft: return "landscapeLeft"
		case .landscapeRight: return "landscapeRight"
		@unknown default: return "unknown"
		}
	}
}

extension CGRect {
	// GUESS: offsets origin.y by minY while keeping size unchanged.
	public func adding(minY: CGFloat) -> CGRect {
		CGRect(x: origin.x, y: origin.y + minY, width: size.width, height: size.height)
	}

	public var center: CGPoint {
		CGPoint(x: midX, y: midY)
	}
}

extension UIFont {
	// GUESS: clamps the scaled system font size to maxSize (when positive) and applies symbolic traits.
	public static func scaledSystemFont(
		ofSize size: CGFloat,
		style: UIFontTextStyle,
		maxSize: CGFloat,
		weight: UIFontWeight,
		traits: UIFontDescriptor.SymbolicTraits
	) -> UIFont {
		let clamped = maxSize > 0 ? min(size, maxSize) : size
		let base = UIFont.systemFont(ofSize: clamped, weight: weight)
		if traits.isEmpty {
			return base
		}
		if let descriptor = base.fontDescriptor().withSymbolicTraits(traits) {
			return UIFont(descriptor: descriptor, size: clamped)
		}
		return base
	}

	// GUESS: applies symbolic traits on top of UIFont.monospacedDigitSystemFont(ofSize:weight:).
	public static func monospacedDigitSystemFont(
		ofSize size: CGFloat,
		weight: UIFontWeight,
		traits: UIFontDescriptor.SymbolicTraits
	) -> UIFont {
		let base = UIFont.monospacedDigitSystemFont(ofSize: size, weight: weight)
		if traits.isEmpty {
			return base
		}
		if let descriptor = base.fontDescriptor().withSymbolicTraits(traits) {
			return UIFont(descriptor: descriptor, size: size)
		}
		return base
	}
}

extension UIColor {
	// GUESS: returns a neutral tint color for selected cells.
	public static var cellSelectionTintColor: UIColor {
		UIColor.systemBlue
	}
}

extension UIDevice {
	// GUESS: desktop Catalyst host is not treated as a slow device.
	public static var isSlow: Bool {
		false
	}
}

private let keyWindowSceneLock = NSLock()
private let keyWindowObserverLock = NSLock()
private weak var storedKeyWindowScene: UIWindowScene?
private var keyWindowObserverAssocKey: UInt8 = 0

private final class KeyWindowSceneObserver {
	private let token: NSObjectProtocol

	init(window: UIWindow) {
		token = NotificationCenter.default.addObserver(
			forName: NSNotification.Name(rawValue: "UIWindowDidBecomeKeyNotification"),
			object: window,
			queue: nil
		) { [weak window] _ in
			if let scene = window?.windowScene {
				UIWindow.keyWindowScene = scene
			}
		}
	}

	deinit {
		NotificationCenter.default.removeObserver(token)
	}
}

extension UIWindow {
	// GUESS: stores the current key window scene weakly in process-global state.
	public static var keyWindowScene: UIWindowScene? {
		get {
			keyWindowSceneLock.lock()
			defer { keyWindowSceneLock.unlock() }
			return storedKeyWindowScene
		}
		set {
			keyWindowSceneLock.lock()
			storedKeyWindowScene = newValue
			keyWindowSceneLock.unlock()
		}
	}

	// GUESS: observes UIWindowDidBecomeKeyNotification once per window and removes observer on dealloc.
	public func registerKeyWindowSceneNotification() {
		keyWindowObserverLock.lock()
		if objc_getAssociatedObject(self, &keyWindowObserverAssocKey) != nil {
			keyWindowObserverLock.unlock()
			return
		}
		keyWindowObserverLock.unlock()

		// Construct and drop any loser outside locks so NotificationCenter never nests under our locks.
		var candidate: KeyWindowSceneObserver? = KeyWindowSceneObserver(window: self)
		keyWindowObserverLock.lock()
		if objc_getAssociatedObject(self, &keyWindowObserverAssocKey) == nil {
			objc_setAssociatedObject(self, &keyWindowObserverAssocKey, candidate, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
			candidate = nil
		}
		keyWindowObserverLock.unlock()
		_ = candidate
	}
}
