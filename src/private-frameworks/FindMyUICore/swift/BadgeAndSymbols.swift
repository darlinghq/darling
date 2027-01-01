// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import FindMyCore
import Foundation
import SwiftUI

// MARK: - BadgeStyle & SymbolView

// GUESS: badge presentation style for Symbol overlays.
public struct BadgeStyle: @unchecked Sendable {
	public struct Shadow: @unchecked Sendable {
		public let color: SwiftUI.Color
		public let radius: Double
		public let x: Double
		public let y: Double

		public init(
			color: SwiftUI.Color = .black.opacity(0.2),
			radius: Double = 2.0,
			x: Double = 0.0,
			y: Double = 1.0
		) {
			self.color = color
			self.radius = radius
			self.x = x
			self.y = y
		}
	}

	public struct Border: @unchecked Sendable {
		public let color: FindMyCore.Symbol.Color
		public let additionalWidth: Double?
		public let shadow: Shadow?

		public init(
			color: FindMyCore.Symbol.Color,
			additionalWidth: Double?,
			shadow: Shadow?
		) {
			self.color = color
			self.additionalWidth = additionalWidth
			self.shadow = shadow
		}
	}

	public enum Placement: Equatable, Hashable, Sendable {
		public enum Alignment: Equatable, Hashable, Sendable {
			case topTrailing
			case topLeading
			case bottomLeading
			case bottomTrailing

			internal var swiftUIAlignment: SwiftUI.Alignment {
				switch self {
				case .topTrailing:
					return .topTrailing
				case .topLeading:
					return .topLeading
				case .bottomLeading:
					return .bottomLeading
				case .bottomTrailing:
					return .bottomTrailing
				}
			}
		}

		case anchored(Alignment)
	}

	public let badgeIconFont: Font?
	public let supportsDynamicSize: Bool
	public let placement: Placement
	public let border: Border?

	public init(
		badgeIconFont: Font?,
		supportsDynamicSize: Bool,
		placement: Placement,
		border: Border?
	) {
		self.badgeIconFont = badgeIconFont
		self.supportsDynamicSize = supportsDynamicSize
		self.placement = placement
		self.border = border
	}
}

private func swiftUIColor(for symbolColor: FindMyCore.Symbol.Color) -> SwiftUI.Color {
	switch symbolColor {
	case .gray:
		return .gray
	@unknown default:
		return .gray
	}
}

// GUESS: SF Symbol rendering view configured by FindMyCore.Symbol and SymbolView.Style.
public struct SymbolView: View {
	public struct Style: @unchecked Sendable {
		public let badgeIconFont: Font?
		public let prefersCircleVariant: Bool
		public let supportsDynamicSize: Bool
		public let isMonochrome: Bool
		public let forcedColor: SwiftUI.Color?

		public init(
			badgeIconFont: Font?,
			prefersCircleVariant: Bool,
			supportsDynamicSize: Bool,
			isMonochrome: Bool,
			forcedColor: SwiftUI.Color?
		) {
			self.badgeIconFont = badgeIconFont
			self.prefersCircleVariant = prefersCircleVariant
			self.supportsDynamicSize = supportsDynamicSize
			self.isMonochrome = isMonochrome
			self.forcedColor = forcedColor
		}
	}

	public let info: FindMyCore.Symbol?
	public let style: Style

	public init(info: FindMyCore.Symbol?, style: Style) {
		self.info = info
		self.style = style
	}

	private func resolvedSystemName(for systemName: String) -> String {
		guard style.prefersCircleVariant && !systemName.contains(".circle") else {
			return systemName
		}
		if systemName.hasSuffix(".fill") {
			return "\(systemName.dropLast(5)).circle.fill"
		}
		return "\(systemName).circle"
	}

	public var body: some View {
		if let info {
			let resolvedName = resolvedSystemName(for: info.systemName)
			let tint = style.forcedColor ?? (style.isMonochrome ? .primary : swiftUIColor(for: info.color))
			Image(systemName: resolvedName)
				.font(style.badgeIconFont)
				.foregroundStyle(tint)
		}
	}
}

public extension View {
	@ViewBuilder
	func badge(_ symbol: FindMyCore.Symbol?, style: BadgeStyle) -> some View {
		switch style.placement {
		case .anchored(let alignment):
			self.overlay(alignment: alignment.swiftUIAlignment) {
				if let symbol {
					SymbolView(
						info: symbol,
						style: SymbolView.Style(
							badgeIconFont: style.badgeIconFont,
							prefersCircleVariant: true,
							supportsDynamicSize: style.supportsDynamicSize,
							isMonochrome: false,
							forcedColor: nil
						)
					)
				}
			}
		}
	}
}

