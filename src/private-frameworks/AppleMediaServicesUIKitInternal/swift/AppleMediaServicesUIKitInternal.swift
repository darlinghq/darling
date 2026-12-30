// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import SwiftUI

// GUESS: primary or secondary action button displayed in OnBoardingView.
public struct OnBoardingActionButton {
	public let title: Text
	public let action: () -> Void

	public init(_ title: Text, action: @escaping () -> Void) {
		self.title = title
		self.action = action
	}
}

// GUESS: header, caption, and background presentation configuration for OnBoardingView.
public struct OnBoardingContent {
	public enum TitleStyle {
		case corpId(Image, Text)
	}

	public let titleStyle: TitleStyle
	public let alternateCaption: Text?
	public let hideBackground: Bool

	public init(
		_ titleStyle: TitleStyle,
		alternateCaption: Text? = nil,
		hideBackground: Bool = false
	) {
		self.titleStyle = titleStyle
		self.alternateCaption = alternateCaption
		self.hideBackground = hideBackground
	}
}

// GUESS: SwiftUI onboarding sheet view rendering header, optional caption, actions, and background.
public struct OnBoardingView<Background: View>: View {
	public let content: OnBoardingContent
	public let bundleIdentifier: String
	public let primaryButton: OnBoardingActionButton
	public let secondaryButton: OnBoardingActionButton?
	public let background: () -> Background

	public init(
		content: OnBoardingContent,
		bundleIdentifier: String,
		primaryButton: OnBoardingActionButton,
		secondaryButton: OnBoardingActionButton? = nil,
		@ViewBuilder background: @escaping () -> Background
	) {
		self.content = content
		self.bundleIdentifier = bundleIdentifier
		self.primaryButton = primaryButton
		self.secondaryButton = secondaryButton
		self.background = background
	}

	public var body: some View {
		ZStack {
			if !content.hideBackground {
				background()
			}
			VStack(spacing: 16) {
				switch content.titleStyle {
				case let .corpId(image, title):
					image
					title
				}
				if let caption = content.alternateCaption {
					caption
				}
				Button(action: primaryButton.action) {
					primaryButton.title
				}
				if let secondaryButton {
					Button(action: secondaryButton.action) {
						secondaryButton.title
					}
				}
			}
		}
	}
}
