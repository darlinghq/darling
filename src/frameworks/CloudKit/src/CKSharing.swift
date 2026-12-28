// Copyright (C) 2026 Darling developers
//
// The Swift forms of CloudKit's sharing API that are part of the framework itself.

@_exported import CloudKit // Clang module

@available(macOS 10.12, *)
extension CKShare.Participant {
    public var participantID: String { __participantID }
}
