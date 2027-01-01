// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

extension EKSpan {
    // GUESS: the raw value macOS uses is not known. It only has to differ from the two documented spans,
    // and no event store of Darling acts on it.
    public static var automaticChange: EKSpan { EKSpan(rawValue: 2) }
}
