// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Foundation
import SwiftUI
import os

// A global constant is initialised once, so each of these is logged once.
func noteGuess(_ text: StaticString) {
	os_log(text, log: OSLog(subsystem: "org.darlinghq.TipsUI", category: "guess"), type: .default)
}

// GUESS: the cases are not named anywhere.
@objc public enum ContentMessageType: Int {
	case unspecified = 0
}

private let noContentTitle = "No tips"
private let noContentMessage = "Darling has no tips content."

@objc(ContentMessageViewModel)
public class ContentMessageViewModel: NSObject {
	let title: String
	let message: String

	public init(type: ContentMessageType, additionalContext: String?, defaultMessage: String?) {
		title = noContentTitle
		message = defaultMessage ?? noContentMessage
		super.init()
	}

	public convenience init(error: NSError?, defaultMessage: String?) {
		self.init(type: .unspecified, additionalContext: nil, defaultMessage: defaultMessage)
	}
}

public struct ContentMessageView: View {
	let model: ContentMessageViewModel
	let maxWidth: CGFloat

	public init(with model: ContentMessageViewModel, maxWidth: CGFloat) {
		self.model = model
		self.maxWidth = maxWidth
	}

	public var body: some View {
		VStack(spacing: 8) {
			Text(model.title).font(.headline)
			Text(model.message)
		}
		.frame(maxWidth: maxWidth)
		.padding()
	}

	static var noContent: ContentMessageView {
		ContentMessageView(with: ContentMessageViewModel(type: .unspecified, additionalContext: nil, defaultMessage: nil),
			maxWidth: 400)
	}
}
