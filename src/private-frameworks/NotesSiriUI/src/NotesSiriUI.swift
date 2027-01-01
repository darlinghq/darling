// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import SwiftUI

public struct NotesSiriSingleNoteView: View {
    private let identifier: String

    public init(identifier: String) {
        self.identifier = identifier
    }

    public var body: some View { EmptyView() }
}

public struct NotesSiriListView: View {
    private let noteIdentifier: String
    private let headerText: String?

    public init?(noteIdentifier: String, headerText: String?) {
        self.noteIdentifier = noteIdentifier
        self.headerText = headerText
    }

    public var body: some View { EmptyView() }
}
