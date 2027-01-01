// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

/// The features that the Mail app asks about. Darling has none of them, so they are off.
public enum MailFeatureFlag {
    case quickReply
    case dropToChangeCategories

    public var isEnabled: Bool { false }
}
