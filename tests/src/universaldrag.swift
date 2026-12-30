// SPDX-License-Identifier: GPL-3.0-or-later
// UniversalDrag private Swift framework.

import CoreGraphics
import Darwin
import Foundation
import UniversalDrag

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

final class MinimalDelegate: DragController.Delegate {
	func dragController(_ controller: DragController, send data: Data, to device: UUID, completion: (() -> Void)?) {
		completion?()
	}

	func dragControllerDidUpdateBadge(_ controller: DragController, style: DragBadgeStyle) {}
}

final class RecordingDelegate: DragController.Delegate {
	var surrogateEndedCount = 0
	var lastSuccess: Bool?

	func dragController(_ controller: DragController, send data: Data, to device: UUID, completion: (() -> Void)?) {
		completion?()
	}

	func dragControllerDidUpdateBadge(_ controller: DragController, style: DragBadgeStyle) {}

	func dragControllerSurrogateEnded(_ controller: DragController, success: Bool, error: (any Error)?) {
		surrogateEndedCount += 1
		lastSuccess = success
	}
}

// 1. DragBadgeStyle Equatable
let styles: [DragBadgeStyle] = [.notAllowed, .copy, .link, .delete, .generic]
for i in styles.indices {
	for j in styles.indices {
		check((styles[i] == styles[j]) == (i == j), "DragBadgeStyle \(i) == \(j)")
	}
}

// 2. DragController lifecycle, weak delegate, previewScaleFactor, uuid
let controller = DragController()
let other = DragController()
check(controller.uuid != other.uuid, "distinct DragController UUIDs")
check(!controller.isActive(), "starts inactive")
controller.previewScaleFactor = 2.0
check(controller.previewScaleFactor == 2.0, "previewScaleFactor updates")

// Default delegate extension methods
let minimal = MinimalDelegate()
var completionCalled = false
minimal.dragController(controller, sendContentData: Data([1, 2]), to: other.uuid) {
	completionCalled = true
}
check(completionCalled, "default sendContentData invokes completion")
minimal.dragControllerSurrogateWillPrepareLocalDrag(controller, at: CGPoint(x: 1, y: 2))
minimal.dragControllerSurrogateDidPrepareLocalDrag(controller, at: CGPoint(x: 3, y: 4))
minimal.dragControllerSurrogateDidEndTracking(controller, success: true)
minimal.dragControllerSurrogateEnded(controller, success: false, error: nil)

// Surrogate lifecycle + cancel notification
let recorder = RecordingDelegate()
controller.delegate = recorder
controller.startSurrogate()
check(controller.isActive(), "active after startSurrogate")
controller.peerDevice(uuid: other.uuid, didReceiveData: Data([0xAA]))
controller.cancel()
check(!controller.isActive(), "inactive after cancel")
check(recorder.surrogateEndedCount == 1 && recorder.lastSuccess == false, "cancel notifies surrogateEnded")
controller.cancel()
check(recorder.surrogateEndedCount == 1, "idempotent second cancel")

// Forwarding lifecycle with DragSessionProxy + ForwardingEvent
var rawDrag = OpaqueCoreDrag(_reserved: 0)
let fakePasteboardObj = NSObject()
let fakePasteboard = unsafeBitCast(fakePasteboardObj, to: CFPasteboard.self)
var endedEvents = 0
withUnsafeMutablePointer(to: &rawDrag) { dragPtr in
	let proxy = DragController.DragSessionProxy(coreDrag: dragPtr, pasteboard: fakePasteboard)
	controller.startForwarding(drag: proxy, at: CGPoint(x: 10, y: 20)) { event in
		switch event {
		case .readyForInitiatingDragEvent, .readyForDragEvents:
			break
		case .forwardingEnded(let success, let error):
			if !success && error == nil { endedEvents += 1 }
		@unknown default:
			break
		}
	}
	check(controller.isActive(), "active after startForwarding")
	controller.cancel()
	check(!controller.isActive(), "inactive after forwarding cancel")
	check(endedEvents == 1, "forwarding cancel delivers forwardingEnded(false, nil)")

	// Direct surrogate <-> forwarding transitions and re-entrant cancel callback
	var transitionEnded = 0
	var reentrantEnded = 0
	controller.startSurrogate()
	controller.startForwarding(drag: proxy, at: CGPoint(x: 1, y: 1)) { event in
		if case .forwardingEnded(let success, let error) = event, !success && error == nil {
			transitionEnded += 1
			controller.startForwarding(drag: proxy, at: CGPoint(x: 2, y: 2)) { inner in
				if case .forwardingEnded(let ok, let err) = inner, !ok && err == nil {
					reentrantEnded += 1
				}
			}
		}
	}
	check(recorder.surrogateEndedCount == 2, "startForwarding ends prior surrogate")
	controller.startSurrogate()
	check(transitionEnded == 1, "startSurrogate ends prior forwarding")
	check(recorder.surrogateEndedCount == 3, "re-entrant startForwarding ends intermediate surrogate")
	check(controller.isActive(), "re-entrant forwarding remains active")
	controller.cancel()
	check(reentrantEnded == 1 && !controller.isActive(), "cancel ends re-entrant forwarding only")
	check(recorder.surrogateEndedCount == 3, "no dual surrogate notification on cancel")
}

// Weak delegate release
weak var weakDelegate: RecordingDelegate?
do {
	let temp = RecordingDelegate()
	weakDelegate = temp
	controller.delegate = temp
}
check(weakDelegate == nil, "delegate reference is weak")

// 3. Direct dlsym verification of all 40 imported symbols
let expectedSymbols = [
	"$s13UniversalDrag0B10BadgeStyleOMa",
	"$s13UniversalDrag0B10ControllerC0B12SessionProxyC04coreB010pasteboardAESpySo010OpaqueCoreB0VG_So15CFPasteboardRefatcfc",
	"$s13UniversalDrag0B10ControllerC0B12SessionProxyCMa",
	"$s13UniversalDrag0B10ControllerC10peerDevice4uuid14didReceiveDatay10Foundation4UUIDV_AG0I0VtFTj",
	"$s13UniversalDrag0B10ControllerC14startSurrogateyyFTj",
	"$s13UniversalDrag0B10ControllerC15ForwardingEventOMa",
	"$s13UniversalDrag0B10ControllerC15startForwarding4drag2at22forwardingEventHandleryAC0B12SessionProxyC_So7CGPointVyAC0eI0OctFTj",
	"$s13UniversalDrag0B10ControllerC18previewScaleFactor12CoreGraphics7CGFloatVvsTj",
	"$s13UniversalDrag0B10ControllerC4uuid10Foundation4UUIDVvgTj",
	"$s13UniversalDrag0B10ControllerC6cancelyyFTj",
	"$s13UniversalDrag0B10ControllerC8DelegatePAAE04dragC0_15sendContentData2to10completionyAC_10Foundation0H0VAJ4UUIDVyycSgtF",
	"$s13UniversalDrag0B10ControllerC8DelegatePAAE04dragC14SurrogateEnded_7success5erroryAC_Sbs5Error_pSgtF",
	"$s13UniversalDrag0B10ControllerC8DelegatePAAE04dragC23SurrogateDidEndTracking_7successyAC_SbtF",
	"$s13UniversalDrag0B10ControllerC8DelegatePAAE04dragc24SurrogateDidPrepareLocalB0_2atyAC_So7CGPointVtF",
	"$s13UniversalDrag0B10ControllerC8DelegatePAAE04dragc25SurrogateWillPrepareLocalB0_2atyAC_So7CGPointVtF",
	"$s13UniversalDrag0B10ControllerC8delegateAC8Delegate_pSgvsTj",
	"$s13UniversalDrag0B10ControllerC8isActiveSbyFTj",
	"$s13UniversalDrag0B10ControllerCACycfc",
	"$s13UniversalDrag0B10ControllerCMa",
	"$s13UniversalDrag0B10BadgeStyleO10notAllowedyA2CmFWC",
	"$s13UniversalDrag0B10BadgeStyleO4copyyA2CmFWC",
	"$s13UniversalDrag0B10BadgeStyleO4linkyA2CmFWC",
	"$s13UniversalDrag0B10BadgeStyleO6deleteyA2CmFWC",
	"$s13UniversalDrag0B10BadgeStyleO7genericyA2CmFWC",
	"$s13UniversalDrag0B10BadgeStyleOSQAAMc",
	"$s13UniversalDrag0B10ControllerC15ForwardingEventO018readyForInitiatingbE0yA2EmFWC",
	"$s13UniversalDrag0B10ControllerC15ForwardingEventO08readyForB6EventsyA2EmFWC",
	"$s13UniversalDrag0B10ControllerC15ForwardingEventO15forwardingEndedyAESb_s5Error_pSgtcAEmFWC",
	"$s13UniversalDrag0B10BadgeStyleOMn",
	"$s13UniversalDrag0B10ControllerCMn",
	"$s13UniversalDrag0B10ControllerC8DelegateMp",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragC0_4send2to10completionyAC_10Foundation4DataVAJ4UUIDVyycSgtFTq",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragC0_15sendContentData2to10completionyAC_10Foundation0H0VAJ4UUIDVyycSgtFTq",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragC14DidUpdateBadge_5styleyAC_AA0bH5StyleOtFTq",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragc25SurrogateWillPrepareLocalB0_2atyAC_So7CGPointVtFTq",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragc24SurrogateDidPrepareLocalB0_2atyAC_So7CGPointVtFTq",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragC23SurrogateDidEndTracking_7successyAC_SbtFTq",
	"$s13UniversalDrag0B10ControllerC8DelegateP04dragC14SurrogateEnded_7success5erroryAC_Sbs5Error_pSgtFTq",
	"$s13UniversalDrag0B10ControllerC0B12SessionProxyCMn",
	"$s13UniversalDrag0B10ControllerC15ForwardingEventOMn",
]
let rtldDefault = UnsafeMutableRawPointer(bitPattern: -2)
for sym in expectedSymbols {
	check(dlsym(rtldDefault, sym) != nil, "dlsym \(sym)")
}

exit(failures == 0 ? 0 : 1)
