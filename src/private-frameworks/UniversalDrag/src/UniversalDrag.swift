// SPDX-License-Identifier: GPL-3.0-or-later

import CoreGraphics
import Foundation
@_exported import UniversalDragShims

public enum DragBadgeStyle: Equatable {
	case notAllowed
	case copy
	case link
	case delete
	case generic
}

public class DragController {
	public protocol Delegate: AnyObject {
		func dragController(_ controller: DragController, send data: Data, to device: UUID, completion: (() -> Void)?)
		func dragController(_ controller: DragController, sendContentData data: Data, to device: UUID, completion: (() -> Void)?)
		func dragControllerDidUpdateBadge(_ controller: DragController, style: DragBadgeStyle)
		func dragControllerSurrogateWillPrepareLocalDrag(_ controller: DragController, at point: CGPoint)
		func dragControllerSurrogateDidPrepareLocalDrag(_ controller: DragController, at point: CGPoint)
		func dragControllerSurrogateDidEndTracking(_ controller: DragController, success: Bool)
		func dragControllerSurrogateEnded(_ controller: DragController, success: Bool, error: (any Error)?)
	}

	public class DragSessionProxy {
		private let coreDrag: UnsafeMutablePointer<OpaqueCoreDrag>
		private let pasteboard: CFPasteboard

		public init(coreDrag: UnsafeMutablePointer<OpaqueCoreDrag>, pasteboard: CFPasteboard) {
			self.coreDrag = coreDrag
			self.pasteboard = pasteboard
		}
	}

	public enum ForwardingEvent {
		case readyForInitiatingDragEvent
		case readyForDragEvents
		case forwardingEnded(Bool, (any Error)?)
	}

	private enum State {
		case idle
		case surrogate
		case forwarding((ForwardingEvent) -> Void)
	}

	public private(set) var uuid: UUID
	public weak var delegate: (any Delegate)?
	public var previewScaleFactor: CGFloat = 1.0

	private var state: State = .idle

	public init() {
		self.uuid = UUID()
	}

	public func isActive() -> Bool {
		if case .idle = state {
			return false
		}
		return true
	}

	private func notifyCancelled(_ previous: State) {
		switch previous {
		case .idle:
			break
		case .surrogate:
			delegate?.dragControllerSurrogateEnded(self, success: false, error: nil)
		case .forwarding(let handler):
			handler(.forwardingEnded(false, nil))
		}
	}

	public func startSurrogate() {
		let previous = state
		state = .surrogate
		notifyCancelled(previous)
	}

	public func startForwarding(
		drag: DragSessionProxy,
		at point: CGPoint,
		forwardingEventHandler: @escaping (ForwardingEvent) -> Void
	) {
		_ = (drag, point)
		let previous = state
		state = .forwarding(forwardingEventHandler)
		notifyCancelled(previous)
	}

	public func cancel() {
		let previous = state
		state = .idle
		notifyCancelled(previous)
	}

	public func peerDevice(uuid: UUID, didReceiveData data: Data) {
		_ = (uuid, data)
	}
}

public extension DragController.Delegate {
	func dragController(_ controller: DragController, sendContentData data: Data, to device: UUID, completion: (() -> Void)?) {
		completion?()
	}

	func dragControllerSurrogateWillPrepareLocalDrag(_ controller: DragController, at point: CGPoint) {}

	func dragControllerSurrogateDidPrepareLocalDrag(_ controller: DragController, at point: CGPoint) {}

	func dragControllerSurrogateDidEndTracking(_ controller: DragController, success: Bool) {}

	func dragControllerSurrogateEnded(_ controller: DragController, success: Bool, error: (any Error)?) {}
}
