// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Contacts
import Foundation
import SwiftUI

// MARK: - AsyncButton & GenericControl

// GUESS: SwiftUI Button executing an async action with in-progress state tracking.
public struct AsyncButton<Label: View>: View {
	private let role: ButtonRole?
	private let action: () async -> Void
	private let label: () -> Label
	private let forceInProgressState: Bool
	private let wantsDefaultProgressView: Bool
	@State private var isRunning: Bool = false

	public init(
		role: ButtonRole?,
		action: @escaping () async -> Void,
		@ViewBuilder label: @escaping () -> Label,
		forceInProgressState: Bool,
		wantsDefaultProgressView: Bool
	) {
		self.role = role
		self.action = action
		self.label = label
		self.forceInProgressState = forceInProgressState
		self.wantsDefaultProgressView = wantsDefaultProgressView
	}

	public var body: some View {
		let inProgress = forceInProgressState || isRunning
		return Button(role: role) {
			guard !isRunning else {
				return
			}
			isRunning = true
			let work = action
			Task { @MainActor in
				defer { isRunning = false }
				await work()
			}
		} label: {
			if inProgress && wantsDefaultProgressView {
				ProgressView()
			} else {
				label()
			}
		}
		.disabled(inProgress)
	}
}

// GUESS: duration choices for offering location sharing.
public enum OfferLocationDuration: Equatable, Hashable, Sendable {
	case indefinitely
	case pin
	case oneHour
	case endOfDay
}

// GUESS: configurable button or location-sharing menu control.
public struct GenericControl: View {
	public enum Info: Hashable, Equatable {
		public struct Label: Hashable, Equatable, Sendable {
			public let title: String
			public let symbol: String?
			public let forceStyleProminent: Bool
			public let forceInProgressState: Bool
			public let forceDisabledState: Bool

			public init(
				title: String,
				symbol: String?,
				forceStyleProminent: Bool,
				forceInProgressState: Bool,
				forceDisabledState: Bool
			) {
				self.title = title
				self.symbol = symbol
				self.forceStyleProminent = forceStyleProminent
				self.forceInProgressState = forceInProgressState
				self.forceDisabledState = forceDisabledState
			}
		}

		case button(Label, @MainActor @Sendable () async -> Void)
		case _offerLocationMenu(
			compactTitleOnly: Bool,
			fromEmailDescription: String?,
			forceInProgressState: Bool,
			forceDisabledState: Bool,
			action: @MainActor @Sendable (OfferLocationDuration) async -> Void
		)

		public static func offerLocationMenu(
			compactTitleOnly: Bool,
			fromEmailDescription: String?,
			forceInProgressState: Bool,
			forceDisabledState: Bool,
			action: @escaping @MainActor @Sendable (OfferLocationDuration) async -> Void
		) -> Info {
			return ._offerLocationMenu(
				compactTitleOnly: compactTitleOnly,
				fromEmailDescription: fromEmailDescription,
				forceInProgressState: forceInProgressState,
				forceDisabledState: forceDisabledState,
				action: action
			)
		}

		public static func == (lhs: Info, rhs: Info) -> Bool {
			switch (lhs, rhs) {
			case let (.button(lLabel, _), .button(rLabel, _)):
				return lLabel == rLabel
			case let (
				._offerLocationMenu(lc, lf, lp, ld, _),
				._offerLocationMenu(rc, rf, rp, rd, _)
			):
				return lc == rc && lf == rf && lp == rp && ld == rd
			default:
				return false
			}
		}

		public func hash(into hasher: inout Hasher) {
			switch self {
			case .button(let label, _):
				hasher.combine(0)
				hasher.combine(label)
			case let ._offerLocationMenu(compactTitleOnly, fromEmailDescription, forceInProgressState, forceDisabledState, _):
				hasher.combine(1)
				hasher.combine(compactTitleOnly)
				hasher.combine(fromEmailDescription)
				hasher.combine(forceInProgressState)
				hasher.combine(forceDisabledState)
			}
		}
	}

	public let info: Info
	public let matchingSizeOfInfos: [Info]

	public init(info: Info, matchingSizeOfInfos: [Info]) {
		self.info = info
		self.matchingSizeOfInfos = matchingSizeOfInfos
	}

	public var body: some View {
		switch info {
		case let .button(label, action):
			AsyncButton(
				role: nil,
				action: { await action() },
				label: {
					HStack {
						if let symbol = label.symbol {
							Image(systemName: symbol)
						}
						Text(label.title)
					}
				},
				forceInProgressState: label.forceInProgressState,
				wantsDefaultProgressView: true
			)
			.disabled(label.forceDisabledState)
		case let ._offerLocationMenu(compactTitleOnly, _, forceInProgressState, forceDisabledState, action):
			let title = compactTitleOnly ? "Share" : "Share My Location"
			AsyncButton(
				role: nil,
				action: { await action(.oneHour) },
				label: { Text(title) },
				forceInProgressState: forceInProgressState,
				wantsDefaultProgressView: true
			)
			.disabled(forceDisabledState)
		}
	}
}

// GUESS: stack laying out multiple GenericControl items.
public struct DynamicControlsStack: View {
	public let controls: [GenericControl.Info]
	public let isSameWidthWhenHorizontal: Bool
	public let isSameWidthWhenVertical: Bool

	public init(
		controls: [GenericControl.Info],
		isSameWidthWhenHorizontal: Bool,
		isSameWidthWhenVertical: Bool
	) {
		self.controls = controls
		self.isSameWidthWhenHorizontal = isSameWidthWhenHorizontal
		self.isSameWidthWhenVertical = isSameWidthWhenVertical
	}

	public var body: some View {
		HStack {
			ForEach(Array(controls.enumerated()), id: \.offset) { _, control in
				GenericControl(info: control, matchingSizeOfInfos: controls)
			}
		}
	}
}

// MARK: - PlatterWithIcon

// GUESS: circular platter displaying an avatar or icon.
public struct PlatterWithIcon: View {
	public enum Icon {
		case _avatar(CNContact?)

		public static func avatar(_ contact: CNContact?) -> Icon {
			return ._avatar(contact)
		}
	}

	public struct Style: Equatable, Hashable, Sendable {
		internal let size: Double

		internal init(size: Double) {
			self.size = size
		}

		public static func listLeadingIcon() -> Style {
			return Style(size: 36.0)
		}
	}

	public let icon: Icon
	public let style: Style

	public init(icon: Icon, style: Style) {
		self.icon = icon
		self.style = style
	}

	public var body: some View {
		switch icon {
		case ._avatar(let contact):
			ZStack {
				Circle().fill(Color.secondary.opacity(0.2))
				Image(systemName: contact != nil ? "person.crop.circle.fill" : "person.crop.circle")
			}
			.frame(width: style.size, height: style.size)
		}
	}
}
