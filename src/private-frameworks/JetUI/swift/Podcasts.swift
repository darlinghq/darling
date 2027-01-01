// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

/// A text and the language it is in. Signatures of PodcastsUI name it; its members are ours.
public final class LanguageAwareString {
	public let string: String
	public let languageCode: String?

	public init(string: String, languageCode: String?) {
		self.string = string
		self.languageCode = languageCode
	}
}
