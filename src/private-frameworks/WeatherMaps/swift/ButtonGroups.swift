// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public struct ButtonGroup {
	public enum Alignment: Equatable, Hashable, Sendable {
		case leading
		case trailing
	}

	public struct Button {
		public enum Content: Equatable, Hashable, Sendable {
			case image(name: String)
		}

		enum Kind {
			case overlayMenu
			case locationPicker
			case currentLocation(isPermissionGranted: Bool, openSettings: () -> Void)
			case zoomIn(action: () -> Void, endAction: () -> Void)
			case zoomOut(action: () -> Void, endAction: () -> Void)
			case dismiss(content: Content, identifier: String?, handler: () -> Void)
		}

		let kind: Kind
		public private(set) var accessibilityLabelText: String?

		init(kind: Kind, accessibilityLabelText: String? = nil) {
			self.kind = kind
			self.accessibilityLabelText = accessibilityLabelText
		}

		public static var overlayMenu: Button {
			Button(kind: .overlayMenu)
		}

		public static var locationPicker: Button {
			Button(kind: .locationPicker)
		}

		public static func currentLocation(
			isPermissionGranted: Bool,
			openSettings: @escaping () -> Void
		) -> Button {
			Button(
				kind: .currentLocation(
					isPermissionGranted: isPermissionGranted,
					openSettings: openSettings
				)
			)
		}

		public static func zoomIn(
			action: @escaping () -> Void,
			endAction: @escaping () -> Void
		) -> Button {
			Button(kind: .zoomIn(action: action, endAction: endAction))
		}

		public static func zoomOut(
			action: @escaping () -> Void,
			endAction: @escaping () -> Void
		) -> Button {
			Button(kind: .zoomOut(action: action, endAction: endAction))
		}

		public static func dismiss(
			_ content: Content,
			identifier: String?,
			handler: @escaping () -> Void
		) -> Button {
			Button(kind: .dismiss(content: content, identifier: identifier, handler: handler))
		}

		public func accessibilityLabel(_ label: String) -> Button {
			Button(kind: kind, accessibilityLabelText: label)
		}
	}

	public let alignment: Alignment
	public let buttons: [Button]

	public init(
		alignment: Alignment,
		@ButtonsBuilder buttons: () -> [Button]
	) {
		self.alignment = alignment
		self.buttons = buttons()
	}

	public static func singleRoundButton(
		alignment: Alignment,
		button: () -> Button
	) -> ButtonGroup {
		ButtonGroup(alignment: alignment) {
			button()
		}
	}
}

@resultBuilder
public enum ButtonsBuilder {
	public static func buildBlock(_ components: [ButtonGroup.Button]...) -> [ButtonGroup.Button] {
		components.flatMap { $0 }
	}

	public static func buildOptional(_ component: [ButtonGroup.Button]?) -> [ButtonGroup.Button] {
		component ?? []
	}

	public static func buildExpression(_ expression: ButtonGroup.Button) -> [ButtonGroup.Button] {
		[expression]
	}
}

@resultBuilder
public enum ButtonGroupsBuilder {
	public static func buildBlock(_ components: [ButtonGroup]...) -> [ButtonGroup] {
		components.flatMap { $0 }
	}

	public static func buildEither(first component: [ButtonGroup]) -> [ButtonGroup] {
		component
	}

	public static func buildEither(second component: [ButtonGroup]) -> [ButtonGroup] {
		component
	}

	public static func buildOptional(_ component: [ButtonGroup]?) -> [ButtonGroup] {
		component ?? []
	}

	public static func buildExpression(_ expression: ButtonGroup) -> [ButtonGroup] {
		[expression]
	}
}
