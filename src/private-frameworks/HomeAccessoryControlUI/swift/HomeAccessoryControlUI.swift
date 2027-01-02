// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import HomeShims

private func stub(_ name: String = #function) {
	NSLog("STUB: HomeAccessoryControlUI %@ does nothing", name)
}

public struct AccessoryControl {
	public enum ViewSize {
		case large
	}

	public struct ViewSizeConstraint {
		public func allows(size: AccessoryControl.ViewSize) -> Bool {
			stub()
			return false
		}
	}
}

public enum ControlViewType: Equatable {
	case largeSwitch
}

public struct Device {
	public struct Control {
		/// macOS has other cases; the applications name only Primitive. No value is ever made here.
		public enum Kind {
			case unknown

			public enum Primitive: Equatable {
				case incremental
				case binary
			}

			public var primitive: Primitive {
				stub()
				return .binary
			}
		}

		public var sizeConstraint: AccessoryControl.ViewSizeConstraint {
			stub()
			return AccessoryControl.ViewSizeConstraint()
		}

		public var preferredViewType: ControlViewType? {
			stub()
			return nil
		}

		public var kind: Kind {
			stub()
			return .unknown
		}
	}

	public struct ControlModule {
		public static func controls(in modules: [ControlModule]) -> [Control] {
			stub()
			return []
		}
	}
}

/// On macOS a generic class with one argument, the data model of an application.
open class AccessoryControlViewController<Model>: UIViewController {
	public final func test_firstControlFrame(for primitive: Device.Control.Kind.Primitive) -> CGRect? {
		stub()
		return nil
	}

	public final func test_firstControlFrame(_ matches: (Device.Control) -> Bool) -> CGRect? {
		stub()
		return nil
	}

	open func dismissControlView(animated: Bool, completion: (() -> Void)?) {
		stub()
		// Nothing is shown, so it is dismissed at once: the caller waits for the answer.
		completion?()
	}

	public static func test_performanceTestingEnded() {
		stub()
	}

	public static func test_prepareForPerformanceTesting() {
		stub()
	}
}

extension CGRect {
	public var center: CGPoint {
		CGPoint(x: origin.x + size.width / 2, y: origin.y + size.height / 2)
	}
}
