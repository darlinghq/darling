// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import SwiftUI
import UIKit

// MARK: - Onboarding

// GUESS: tray action model for OnboardingWelcomeView.
public struct OnboardingTrayAction: Sendable {
	public enum State: Equatable, Hashable, Sendable {
		case enabled
		case loading
		case disabled
	}

	public enum Style: Equatable, Hashable, Sendable {
		case bold
		case link
	}

	public let title: String
	public let state: State
	public let style: Style
	public let actionHandler: @MainActor @Sendable (OnboardingTrayAction) -> Void

	public init(
		title: String,
		state: State,
		style: Style,
		actionHandler: @escaping @MainActor @Sendable (OnboardingTrayAction) -> Void
	) {
		self.title = title
		self.state = state
		self.style = style
		self.actionHandler = actionHandler
	}
}

// GUESS: bullet item row for OnboardingWelcomeView.
public struct OnboardingBulletedListItem: Equatable, Hashable, Sendable {
	public let title: String
	public let detailText: String
	public let symbolName: String

	public init(title: String, detailText: String, symbolName: String) {
		self.title = title
		self.detailText = detailText
		self.symbolName = symbolName
	}
}

// GUESS: onboarding welcome screen composing header, bulleted items, optional slots, and tray buttons.
public struct OnboardingWelcomeView: View {
	public let title: String
	public let detailText: String?
	public let headerColor: UIColor?
	public let bulletedListItems: [OnboardingBulletedListItem]
	private let primaryContentView: AnyView?
	private let secondaryContentView: AnyView?
	public let captionText: String?
	public let trayActions: [OnboardingTrayAction]?

	public init<PrimaryContent: View>(
		title: String,
		detailText: String?,
		headerColor: UIColor?,
		bulletedListItems: [OnboardingBulletedListItem],
		@ViewBuilder primaryContent: () -> PrimaryContent?,
		secondaryContent: () -> AnyView?,
		captionText: String?,
		trayActions: [OnboardingTrayAction]?
	) {
		self.title = title
		self.detailText = detailText
		self.headerColor = headerColor
		self.bulletedListItems = bulletedListItems
		self.primaryContentView = primaryContent().map { AnyView($0) }
		self.secondaryContentView = secondaryContent()
		self.captionText = captionText
		self.trayActions = trayActions
	}

	public init<PrimaryContent: View, SecondaryContent: View>(
		title: String,
		detailText: String?,
		headerColor: UIColor?,
		bulletedListItems: [OnboardingBulletedListItem],
		@ViewBuilder primaryContent: () -> PrimaryContent?,
		@ViewBuilder secondaryContent: () -> SecondaryContent?,
		captionText: String?,
		trayActions: [OnboardingTrayAction]?
	) {
		self.title = title
		self.detailText = detailText
		self.headerColor = headerColor
		self.bulletedListItems = bulletedListItems
		self.primaryContentView = primaryContent().map { AnyView($0) }
		self.secondaryContentView = secondaryContent().map { AnyView($0) }
		self.captionText = captionText
		self.trayActions = trayActions
	}

	public var body: some View {
		VStack(alignment: .leading, spacing: 12) {
			Text(title).font(.title)
			if let detailText {
				Text(detailText).font(.body)
			}
			if let primaryContentView {
				primaryContentView
			}
			ForEach(Array(bulletedListItems.enumerated()), id: \.offset) { _, item in
				HStack(alignment: .top, spacing: 8) {
					Image(systemName: item.symbolName)
					VStack(alignment: .leading, spacing: 2) {
						Text(item.title).font(.headline)
						Text(item.detailText).font(.subheadline)
					}
				}
			}
			if let secondaryContentView {
				secondaryContentView
			}
			if let captionText {
				Text(captionText).font(.caption)
			}
			if let trayActions {
				ForEach(Array(trayActions.enumerated()), id: \.offset) { _, action in
					Button(action.title) {
						action.actionHandler(action)
					}
					.disabled(action.state != .enabled)
				}
			}
		}
	}
}

// MARK: - Theft and Loss Modal

// GUESS: device category for theft-and-loss disclaimer flows.
public enum DeviceUseCase: Equatable, Hashable, Sendable {
	case mac
	case iPad
	case watch
	case iPhone
}

// GUESS: context describing the device and flow for a theft-and-loss disclaimer modal.
public struct TheftAndLossDisclaimerContext: Equatable, Hashable, Sendable {
	public enum UseCase: Equatable, Hashable, Sendable {
		case findMyApp(DeviceUseCase)
	}

	public let useCase: UseCase
	public let serialNumber: String?

	public init(useCase: UseCase, serialNumber: String?) {
		self.useCase = useCase
		self.serialNumber = serialNumber
	}
}

// GUESS: builder creating a UIViewController for the theft-and-loss disclaimer flow.
public final class TheftAndLossModalBuilder {
	public static func disclaimerViewController(
		context: TheftAndLossDisclaimerContext,
		confirmActionHandler: @escaping @Sendable () -> Void,
		cancelActionHandler: (@Sendable () -> Void)?
	) async throws -> UIViewController {
		_ = confirmActionHandler
		_ = cancelActionHandler
		return await MainActor.run {
			let controller = UIViewController()
			controller.title = context.serialNumber.map { "Theft and Loss (\($0))" } ?? "Theft and Loss"
			return controller
		}
	}
}
