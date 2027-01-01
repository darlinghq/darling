// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import FindMyCore
import Foundation
import SwiftUI

// MARK: - Relative Date Formatting

// GUESS: relative date formatter honoring FindMyCore recency thresholds and display density.
public struct FindMyRelativeDateFormatStyle: @unchecked Sendable {
	public enum DisplayStyle: Equatable, Hashable, Sendable {
		case concise
		case detailed
	}

	public let anchor: Date
	public let displayStyle: DisplayStyle
	public let capitalizationContext: FormatStyleCapitalizationContext
	public let recencyKey: FindMyRelativeDate.RecencyKey?
	public let locale: Locale
	public let calendar: Calendar

	public init(
		anchor: Date,
		displayStyle: DisplayStyle,
		capitalizationContext: FormatStyleCapitalizationContext,
		recencyKey: FindMyRelativeDate.RecencyKey?,
		locale: Locale,
		calendar: Calendar
	) {
		self.anchor = anchor
		self.displayStyle = displayStyle
		self.capitalizationContext = capitalizationContext
		self.recencyKey = recencyKey
		self.locale = locale
		self.calendar = calendar
	}

	internal static func seconds(from duration: Duration) -> TimeInterval {
		let c = duration.components
		return Double(c.seconds) + Double(c.attoseconds) * 1e-18
	}

	private func applyCapitalization(_ raw: String) -> String {
		guard let first = raw.first else {
			return raw
		}
		if capitalizationContext == .middleOfSentence {
			return String(first).lowercased(with: locale) + raw.dropFirst()
		}
		return String(first).uppercased(with: locale) + raw.dropFirst()
	}

	public func format(_ value: Date) -> String {
		let elapsed = anchor.timeIntervalSince(value)
		guard elapsed.isFinite else {
			let base = displayStyle == .concise ? "now" : "just now"
			return applyCapitalization(base)
		}
		if let recencyKey {
			let recencySeconds = Self.seconds(from: recencyKey.recencyDuration)
			if abs(elapsed) <= recencySeconds {
				let label = recencyKey.isLive ? "Live" : "Now"
				return applyCapitalization(label)
			}
		}

		let absSeconds = abs(elapsed)
		let isPast = elapsed >= 0
		if absSeconds < 60 {
			let base = displayStyle == .concise ? "now" : "just now"
			return applyCapitalization(base)
		}

		let valueInt: Int
		let unitShort: String
		let unitLong: String
		if absSeconds < 3600 {
			valueInt = max(1, Int(absSeconds / 60))
			unitShort = "m"
			unitLong = valueInt == 1 ? "minute" : "minutes"
		} else if absSeconds < 86400 {
			valueInt = max(1, Int(absSeconds / 3600))
			unitShort = "h"
			unitLong = valueInt == 1 ? "hour" : "hours"
		} else {
			let clampedDays = min(absSeconds / 86400.0, Double(Int.max).nextDown)
			valueInt = max(1, Int(clampedDays))
			unitShort = "d"
			unitLong = valueInt == 1 ? "day" : "days"
		}

		let formatted: String
		if displayStyle == .concise {
			formatted = isPast ? "\(valueInt)\(unitShort) ago" : "in \(valueInt)\(unitShort)"
		} else {
			formatted = isPast ? "\(valueInt) \(unitLong) ago" : "in \(valueInt) \(unitLong)"
		}
		return applyCapitalization(formatted)
	}
}

// GUESS: SwiftUI Text wrapper formatting a FindMyRelativeDate relative to the current date.
public struct RelativeDateText: View {
	public let forcingPastDate: FindMyRelativeDate
	public let displayStyle: FindMyRelativeDateFormatStyle.DisplayStyle
	public let capitalizationContext: FormatStyleCapitalizationContext
	public let wantsColoredText: Bool
	public let localizerContainer: ((Text) -> Text)?

	public init(
		forcingPastDate: FindMyRelativeDate,
		displayStyle: FindMyRelativeDateFormatStyle.DisplayStyle,
		capitalizationContext: FormatStyleCapitalizationContext,
		wantsColoredText: Bool,
		localizerContainer: ((Text) -> Text)?
	) {
		self.forcingPastDate = forcingPastDate
		self.displayStyle = displayStyle
		self.capitalizationContext = capitalizationContext
		self.wantsColoredText = wantsColoredText
		self.localizerContainer = localizerContainer
	}

	@ViewBuilder
	public var body: some View {
		let now = Date()
		let clamped = min(forcingPastDate.date, now)
		let style = FindMyRelativeDateFormatStyle(
			anchor: now,
			displayStyle: displayStyle,
			capitalizationContext: capitalizationContext,
			recencyKey: forcingPastDate.recencyKey,
			locale: .current,
			calendar: .current
		)
		let rawText = Text(style.format(clamped))
		let rendered = localizerContainer?(rawText) ?? rawText
		let isLiveRecent = forcingPastDate.recencyKey.isLive
			&& abs(now.timeIntervalSince(clamped)) <= FindMyRelativeDateFormatStyle.seconds(from: forcingPastDate.recencyKey.recencyDuration)
		if wantsColoredText {
			rendered.foregroundStyle(isLiveRecent ? Color.green : Color.secondary)
		} else {
			rendered
		}
	}
}

// MARK: - AlertInfo

private final class OnceContinuationBox<Value: Sendable>: @unchecked Sendable {
	private let lock = NSLock()
	private var continuation: CheckedContinuation<Value, Never>?

	init(_ continuation: CheckedContinuation<Value, Never>) {
		self.continuation = continuation
	}

	func resume(returning value: Value) {
		lock.lock()
		let pending = continuation
		continuation = nil
		lock.unlock()
		pending?.resume(returning: value)
	}
}

// GUESS: generic alert model with Sendable action values and CheckedContinuation resolution.
public struct AlertInfo<Value: Sendable>: Sendable {
	public struct ActionInfo: Sendable {
		public enum Style: Equatable, Hashable, Sendable {
			case destructive
			case cancel

			public var role: ButtonRole? {
				switch self {
				case .destructive:
					return .destructive
				case .cancel:
					return .cancel
				}
			}
		}

		public let title: String
		public let style: Style?
		public let value: Value

		public init(title: String, style: Style?, value: Value) {
			self.title = title
			self.style = style
			self.value = value
		}

		public static func okAction(withValue value: Value) -> ActionInfo {
			return ActionInfo(title: "OK", style: nil, value: value)
		}
	}

	public let title: String
	public let message: String
	public let actions: [ActionInfo]

	public init(title: String, message: String, actions: [ActionInfo]) {
		self.title = title
		self.message = message
		self.actions = actions
	}

	public func resolved(with continuation: CheckedContinuation<Value, Never>) -> AlertInfo<@MainActor @Sendable () -> Void> {
		let box = OnceContinuationBox(continuation)
		let mappedActions: [AlertInfo<@MainActor @Sendable () -> Void>.ActionInfo] = actions.map { action in
			let mappedStyle: AlertInfo<@MainActor @Sendable () -> Void>.ActionInfo.Style?
			switch action.style {
			case .destructive:
				mappedStyle = .destructive
			case .cancel:
				mappedStyle = .cancel
			case nil:
				mappedStyle = nil
			}
			let resultValue = action.value
			return AlertInfo<@MainActor @Sendable () -> Void>.ActionInfo(
				title: action.title,
				style: mappedStyle,
				value: { @MainActor in
					box.resume(returning: resultValue)
				}
			)
		}
		return AlertInfo<@MainActor @Sendable () -> Void>(
			title: title,
			message: message,
			actions: mappedActions
		)
	}
}

public extension AlertInfo.ActionInfo where Value == Bool {
	static var cancelAction: AlertInfo<Bool>.ActionInfo {
		return AlertInfo<Bool>.ActionInfo(title: "Cancel", style: .cancel, value: false)
	}

	static var continueAction: AlertInfo<Bool>.ActionInfo {
		return AlertInfo<Bool>.ActionInfo(title: "Continue", style: nil, value: true)
	}
}

public extension AlertInfo.ActionInfo where Value == Void {
	static var okAction: AlertInfo<Void>.ActionInfo {
		return AlertInfo<Void>.ActionInfo(title: "OK", style: nil, value: ())
	}
}

// MARK: - SwiftUI & String Extensions

private struct ExternalIsLoadingKey: EnvironmentKey {
	static let defaultValue: Bool = false
}

public extension EnvironmentValues {
	var externalIsLoading: Bool {
		get { self[ExternalIsLoadingKey.self] }
		set { self[ExternalIsLoadingKey.self] = newValue }
	}
}

public extension Text {
	init(_ key: LocalizedStringKey, localizationTable: FindMyLocalizationTable) {
		self.init(key, tableName: localizationTable.tableName, bundle: localizationTable.tableBundle)
	}
}

public extension String {
	enum ButtonType: Equatable, Hashable, Sendable {
		case done
		case cancel
	}

	static func systemImage(for buttonType: ButtonType) -> String {
		switch buttonType {
		case .done:
			return "checkmark"
		case .cancel:
			return "xmark"
		}
	}
}
