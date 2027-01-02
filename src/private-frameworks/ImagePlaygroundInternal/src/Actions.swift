// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The menu actions of views that show an image or compose one. No view of Darling publishes them.

import SwiftUI

public struct PhotoGridActions {
	public var addCaption: () -> Void { { reportUnavailable() } }
	public var deselectAll: () -> Void { { reportUnavailable() } }
	public var shareOnPresentationChange: (Bool) -> Void { { _ in reportUnavailable() } }
	public var edit: () -> Void { { reportUnavailable() } }
	public var open: () -> Void { { reportUnavailable() } }
	public var duplicate: () -> Void { { reportUnavailable() } }
	public var shareData: [DisplayableImage] { [] }
}

public struct DetailViewActions {
	public var addCaption: () -> Void { { reportUnavailable() } }
	public var reportAConcern: () -> Void { { reportUnavailable() } }
	public var edit: () -> Void { { reportUnavailable() } }
	public var close: () -> Void { { reportUnavailable() } }
	public var share: (() -> Void)? { nil }
	public var duplicate: () -> Void { { reportUnavailable() } }
}

public final class ComposingViewActions {
	private init() {}

	public var saveImage: (() -> Void)? { nil }
	public var chooseFile: (() -> Void)? { nil }
	public var choosePhoto: (() -> Void)? { nil }
	public var share: (() -> Void)? { nil }
	public var takePhoto: (() -> Void)? { nil }

	public func resetPlayground() { reportUnavailable() }
	public func chooseStyle() { reportUnavailable() }
	public func focusPrompt() { reportUnavailable() }
	public func choosePerson() { reportUnavailable() }
}

private struct PhotoGridActionsKey: FocusedValueKey {
	typealias Value = PhotoGridActions
}

private struct DetailViewActionsKey: FocusedValueKey {
	typealias Value = DetailViewActions
}

private struct ComposingViewActionsKey: FocusedValueKey {
	typealias Value = ComposingViewActions
}

extension FocusedValues {
	public var photoGridActions: PhotoGridActions? {
		get { self[PhotoGridActionsKey.self] }
		set { self[PhotoGridActionsKey.self] = newValue }
	}

	public var detailViewActions: DetailViewActions? {
		get { self[DetailViewActionsKey.self] }
		set { self[DetailViewActionsKey.self] = newValue }
	}

	public var composingViewActions: ComposingViewActions? {
		get { self[ComposingViewActionsKey.self] }
		set { self[ComposingViewActionsKey.self] = newValue }
	}
}

extension View {
	/// No view reads the debug settings.
	public func debugSettings(_ settings: ObservableDebugSettings) -> some View {
		self
	}
}
