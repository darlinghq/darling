// Copyright (C) 2026 Lubos Dolezel
//
// The error codes the Swift interface of Speech adds to SFSpeechError.Code. Their values were read on macOS 26.7.3 from
// the public properties.

import Foundation

@available(macOS 26.0, *)
extension SFSpeechError.Code {
    public static var assetLocaleNotAllocated: SFSpeechError.Code { SFSpeechError.Code(rawValue: 10)! }
    public static var tooManyAssetLocalesAllocated: SFSpeechError.Code { SFSpeechError.Code(rawValue: 11)! }
}
