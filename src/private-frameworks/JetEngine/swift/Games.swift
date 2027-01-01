// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Types that signatures of GameStoreKit name. Their requirements are not known, so the protocols have none. None is
// class bound on macOS (GameStoreKit/PROVENANCE.md).

public protocol IntentDispatcher {}
public protocol IntentKindTable {}
public protocol LanguageSource {}
public protocol DeepLinkIntentModel {}
public protocol FlowActionModel: ActionModel {}

// What a real one holds is not known; attributes is ours, for the properties other frameworks add to it.
public struct DeepLink {
	public var attributes: [String: Any] = [:]

	public init() {}
}
