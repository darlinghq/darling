// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CommunicationsUIShims
import Foundation
import UIKit

/// The value for the platform that the program runs on. The other values are not evaluated.
public func PlatformValue<Value>(default defaultValue: @autoclosure () -> Value, iOS: @autoclosure () -> Value? = nil,
	iPadOS: @autoclosure () -> Value? = nil, macOS: @autoclosure () -> Value? = nil, watchOS: @autoclosure () -> Value? = nil,
	visionOS: @autoclosure () -> Value? = nil, tvOS: @autoclosure () -> Value? = nil, iPadUsesiOS: Bool? = nil) -> Value {
	macOS() ?? defaultValue()
}

/// Darkens what is behind the controls of a call. It keeps its settings, but draws nothing yet.
open class GlassDimmingView: UIView {
	/// GUESS: only the size of this type and the name `topLargeVideo` are known; the fields and numbers are our own.
	public struct GradientValues {
		var startOpacity, endOpacity, startLocation, endLocation, height: Double
		var isAtTop: Bool

		public static var topLargeVideo: GradientValues {
			GradientValues(startOpacity: 0.5, endOpacity: 0, startLocation: 0, endLocation: 1, height: 200, isAtTop: true)
		}
	}

	/// GUESS: our own numbers, colors at 80 percent.
	public static var videoMatrix: CAColorMatrix {
		var matrix = CAColorMatrix()
		matrix.m11 = 0.8
		matrix.m22 = 0.8
		matrix.m33 = 0.8
		matrix.m44 = 1
		return matrix
	}

	open var colorMatrix = GlassDimmingView.videoMatrix {
		didSet { Self.logOnce }
	}

	open var backgroundGradientValues = GradientValues.topLargeVideo {
		didSet { Self.logOnce }
	}

	private static let logOnce: Void = NSLog("STUB: CommunicationsUI.GlassDimmingView does not draw its color matrix and gradient")
}

open class FilterMenuViewModel {
	/// Only the case that applications import; the others are not known.
	public enum Action {
		case calls
	}
}
