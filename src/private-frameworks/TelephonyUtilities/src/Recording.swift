// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

/// Who took part in a recorded call, and when the recording started.
public struct RecordingMetadata: Decodable {
    let locale: String
    public let startTimeStamp: Date
    public let localHandle: String
    public let remoteHandle: String
}

public struct RecordingMediaComposer {
    // QUIRK: returns without an error and changes no files. Not documented. Evidence: black-box observation on
    // macOS 26.7.3 with a missing path, an empty directory, a text file, audio files, directories of audio files and
    // a web URL (PROVENANCE.md has the runs).
    // Test: telephonyutilities_swift
    // This is a stub for a real call recording: Darling makes none, and one from a Mac is left as it is, because
    // neither its format nor what macOS does with it is known.
    public static func composeRecording(from url: URL) async throws {}
}
