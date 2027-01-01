// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The views of the Podcasts app. What they would show needs the library or an account, so they say so, in our own words.

import SwiftUI

private struct NotAvailable: View {
	let name: String

	var body: some View {
		logStub(name)
		return Text("Podcasts is not available in Darling.").padding()
	}
}

public struct AutoDownloadPicker: View {
	public enum PickerType {
		case showSettings(String, () -> Void, Bool)
		case macGlobalSettings
	}

	public init(autoDownloadOption: Binding<Int>, showLoadingUI: Binding<Bool>, pickerType: PickerType) {}

	public var body: some View { NotAvailable(name: "AutoDownloadPicker") }
}

public struct DownloadPickerLoadingOverlay: View {
	public init(showOverlaySpinner: Binding<Bool>) {}

	public var body: some View { NotAvailable(name: "DownloadPickerLoadingOverlay") }
}
