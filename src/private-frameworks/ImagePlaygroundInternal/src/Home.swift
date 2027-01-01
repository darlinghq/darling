// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Foundation
import Observation
import SwiftUI

public final class SessionUndoManager {
	var undoManager: UndoManager?

	public init(undoManager: UndoManager?) {
		self.undoManager = undoManager
	}
}

@Observable
final class HomeState {
	var refusedFile = false
	let forceDarkMode: Bool
	@ObservationIgnored let session: SessionUndoManager

	init(forceDarkMode: Bool, session: SessionUndoManager) {
		self.forceDarkMode = forceDarkMode
		self.session = session
	}
}

public final class PlaygroundHomeViewModel {
	// One stored reference: see Settings.swift.
	let state: HomeState

	public init(
		servicesFetcher: ServicesFetcher, appleConnectTokenProvider: GPAppleConnectTokenProvider,
		creationViewStyle: CreationViewStyle, pickerMode: PhotoGridViewModel.PickerMode, forceDarkMode: Bool,
		sessionUndoManager: SessionUndoManager, visionOSHideStylePicker: Bool
	) {
		state = HomeState(forceDarkMode: forceDarkMode, session: sessionUndoManager)
	}

	/// There is no composing view.
	public var composingViewDidAppear: Bool { false }

	public func enterComposing() {
		reportUnavailable()
	}

	public func setUndoManager(_ undoManager: UndoManager?) {
		state.session.undoManager = undoManager
	}

	/// The file is not read.
	public func openFile(at url: URL) {
		state.refusedFile = true
		reportUnavailable()
	}
}

public struct PlaygroundHomeView: View {
	private let viewModel: PlaygroundHomeViewModel

	public init(viewModel: PlaygroundHomeViewModel) {
		self.viewModel = viewModel
	}

	public var body: some View {
		VStack(spacing: 12) {
			Text(verbatim: "Image creation is not available")
				.font(.headline)
			Text(verbatim: "Darling has no model that can create images.")
			if viewModel.state.refusedFile {
				Text(verbatim: "The file was not opened.")
			}
		}
		.padding()
		.frame(maxWidth: .infinity, maxHeight: .infinity)
		.preferredColorScheme(viewModel.state.forceDarkMode ? .dark : nil)
		.onAppear { reportUnavailable() }
	}
}
