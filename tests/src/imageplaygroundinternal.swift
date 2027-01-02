// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// ImagePlaygroundInternal without an image model: nothing claims success. No window is made.
// The focused values are not tested: SwiftUI has no public initialiser for FocusedValues.

import CoreTransferable
import Foundation
import ImagePlaygroundInternal
import Observation
import SwiftUI

nonisolated(unsafe) var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL: \(what)")
		failures += 1
	}
}

let fetcher = ServicesFetcher()
ObservableDebugSettings.shared.servicesFetcher = fetcher
expect(ObservableDebugSettings.shared.servicesFetcher === fetcher, "the debug settings keep the services fetcher")
ObservableDebugSettings.shared.servicesFetcher = nil
expect(ObservableDebugSettings.shared.servicesFetcher == nil, "the services fetcher can be removed")

ExecutionContext.setClientIdentity(.currentProcess)
let model = PlaygroundHomeViewModel(
	servicesFetcher: fetcher, appleConnectTokenProvider: GPAppleConnectTokenProvider(),
	creationViewStyle: .generativePlaygroundApp, pickerMode: .none, forceDarkMode: false,
	sessionUndoManager: SessionUndoManager(undoManager: nil), visionOSHideStylePicker: false)
model.enterComposing()
expect(!model.composingViewDidAppear, "no composing view appears")

weak var undoManager: UndoManager?
autoreleasepool {
	let manager = UndoManager()
	undoManager = manager
	model.setUndoManager(manager)
}
expect(undoManager != nil, "the model keeps the undo manager")
autoreleasepool {
	model.setUndoManager(nil)
}
expect(undoManager == nil, "the model lets go of the undo manager")

// Not folded by the compiler: the runtime looks the conformance up in the framework.
@inline(never) @_optimize(none)
func isTransferable(_ type: Any.Type) -> Bool {
	type is any Transferable.Type
}
expect(isTransferable(DisplayableImage.self), "DisplayableImage is Transferable")

let message = NSSelectorFromString("darlingTestUnknownMessage")
let answer = unsafeBitCast(GPAppleConnectTokenProvider().perform(message), to: UInt.self)
expect(answer == 0, "the token provider answers nil to an unknown message")

nonisolated(unsafe) var changed = false
Observation.withObservationTracking {
	_ = PlaygroundHomeView(viewModel: model).body
} onChange: {
	changed = true
}
expect(!changed, "evaluating the view changes nothing")
model.openFile(at: URL(fileURLWithPath: "/nonexistent"))
expect(changed, "a refused file changes what the view reads")

let unchanged: Any = Text(verbatim: "x").debugSettings(ObservableDebugSettings.shared)
expect(type(of: unchanged) == Text.self, "debugSettings returns the view itself")

if failures > 0 {
	exit(1)
}
print("PASS: imageplaygroundinternal")
