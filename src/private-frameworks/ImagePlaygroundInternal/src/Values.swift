// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import CoreTransferable
import Foundation
import UniformTypeIdentifiers

/// Darling makes no image and shows none from the photo library, so this type has no values.
public enum DisplayableImage {}

extension DisplayableImage: Transferable {
	// GUESS: the content type.
	public static var transferRepresentation: some TransferRepresentation {
		DataRepresentation(exportedContentType: .png) { (image: DisplayableImage) -> Data in
			switch image {}
		}
	}
}

public enum CreationViewStyle {
	case generativePlaygroundApp
}

public final class PhotoGridViewModel {
	public enum PickerMode {
		case none
	}

	private init() {}
}

public struct ExecutionContext {
	public enum GPClientIdentity {
		case currentProcess
	}

	/// There is no generation service that would need to know who asks.
	public static func setClientIdentity(_ identity: GPClientIdentity) {}
}
