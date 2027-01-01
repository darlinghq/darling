// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Combine
import CoreGraphics
@preconcurrency import Foundation
import QuartzCore
import ScreenSharingKitShim
import UniversalHID

// MARK: - HID, Animation, System & Accessibility Concretions

open class UHIDBackedHIDServicePrimitives: HIDServicePrimitives {
	public let basicMouseServiceID: UInt64 = 1
	public let basicKeyboardServiceID: UInt64 = 2
	private let subject: CurrentValueSubject<Set<SSKHIDServiceProperties>, Never>

	public init() {
		let initial: Set<SSKHIDServiceProperties> = [
			SSKHIDServiceProperties(serviceID: 1),
			SSKHIDServiceProperties(serviceID: 2),
		]
		self.subject = CurrentValueSubject(initial)
	}

	public var currentHIDServices: Set<SSKHIDServiceProperties> {
		subject.value
	}

	public var currentHIDServicesPublisher: AnyPublisher<Set<SSKHIDServiceProperties>, Never> {
		subject.eraseToAnyPublisher()
	}

	public func lookUpServiceInfo(for report: HIDReport, senderID: UInt64) -> (serviceID: UInt64, properties: SSKHIDServiceProperties)? {
		_ = report
		let props = SSKHIDServiceProperties(serviceID: senderID)
		return (serviceID: senderID, properties: props)
	}
}

private final class DefaultHIDEventObserverPrimitives: HIDEventObserverPrimitives {
	var coordinateTransform: CGAffineTransform = .identity
	let eventMask: HIDEventMask

	init(eventMask: HIDEventMask) {
		self.eventMask = eventMask
	}

	func processEvent(_ event: NSEvent) -> [(report: HIDReport, senderID: UInt64)] {
		_ = event
		return []
	}
}

open class UHIDBackedHIDEventObserverPrimitivesVendor: HIDEventObserverPrimitivesVendor {
	public init() {}

	public func createHIDEventObserverPrimitives(eventMask: HIDEventMask) -> any HIDEventObserverPrimitives {
		DefaultHIDEventObserverPrimitives(eventMask: eventMask)
	}
}

open class CABackedMicaAnimationPrimitives: MicaAnimationPrimitives {
	public let packageName: String
	public let bundle: Bundle
	public var packageLayer: CALayer?
	public var currentState: CAState?
	public var allStates: [CAState] = []

	public init(packageName: String, bundle: Bundle) {
		self.packageName = packageName
		self.bundle = bundle
		self.packageLayer = CALayer()
	}

	public func setCurrentState(to stateName: String) {
		currentState = allStates.first { $0.name == stateName }
	}

	public func setInitialStates(transitionSpeed: Float) {
		_ = transitionSpeed
	}

	public func setCurrentStateToPackageLayer(transitionSpeed: Float) {
		_ = transitionSpeed
	}
}

public struct NSAppBackedTerminationPrimitives: TerminationPrimitives {
	public init() {}

	public func terminate() {
		NSApplication.shared.terminate(nil)
	}
}

open class NSWorkspaceBackedApplicationLaunchPrimitives: ApplicationLaunchPrimitives {
	public init() {}

	public func openApplication(at url: URL) {
		_ = NSWorkspace.shared.open(url)
	}

	public func urlForApplication(for bundleIdentifier: String) -> URL? {
		NSWorkspace.shared.urlForApplication(withBundleIdentifier: bundleIdentifier)
	}
}

open class NotificationsBackedAccessibilityStatePrimitives: AccessibilityStatePrimitives {
	private let subject = CurrentValueSubject<Bool, Never>(false)

	public init() {}

	public var currentStateNeedsAccessibility: Bool { subject.value }

	public var accessibilityNotifications: AnyPublisher<Bool, Never> {
		subject.eraseToAnyPublisher()
	}
}

private final class DefaultAccessibilityClientPrimitives: AccessibilityClientPrimitives {
	var outgoingAccessibilityMessagesStream: any AsyncSequence<AccessibilityMessage, Never> {
		AsyncStream<AccessibilityMessage> { $0.finish() }
	}

	func addAccessibilityOverlayView(to view: NSView) { _ = view }
	func startAccessibility(remoteDeviceID: String, deviceSize: CGSize) { _ = (remoteDeviceID, deviceSize) }
	func stopAccessibility() {}
	func processAccessibilityDataFromClient(_ data: Data) { _ = data }
}

open class AXPBackedAccessibilityClientPrimitivesVendor: Vending {
	public typealias VendedType = any AccessibilityClientPrimitives

	public init() {}

	public func vend() -> any AccessibilityClientPrimitives {
		DefaultAccessibilityClientPrimitives()
	}
}
