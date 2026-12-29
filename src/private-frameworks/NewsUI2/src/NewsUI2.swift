// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import TeaFoundation

// GUESS: the requirements are those whose method descriptors applications import.
public protocol ProxyContainerProvider {
	func createSceneContainer() -> Any
	func createCarPlaySceneContainer() -> Any
	var assemblies: [AssemblyType] { get }
	var bundleAssemblies: [BundleAssemblyType] { get }
}

// GUESS: what it holds and who makes it are not known. It plays nothing.
public struct AudioAppIntentHandler {
	public func handleAudioPlayback(for identifier: String) { _ = playbackLogged }

	public func pause() { _ = pauseLogged }
}

// The lines of the Objective-C stub classes, once each.
private func logStub(_ name: String) {
	NSLog("%@", "Stub called: \(name) in \(String(reflecting: AudioAppIntentHandler.self))")
}
private let playbackLogged: Void = logStub("handleAudioPlayback(for:)")
private let pauseLogged: Void = logStub("pause()")
