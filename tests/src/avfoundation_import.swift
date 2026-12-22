//
// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

// Typecheck test: the Swift names the AVFoundation headers give the constants, error type and NSValue
// members that the Swift AVFoundation overlay and its clients use. Not run, only compiled:
//   swiftc -frontend -typecheck tests/src/avfoundation_import.swift -target arm64-apple-macosx26.0 -sdk <SDK>

import AVFoundation
import CoreMedia
import Foundation

func fileAndMediaTypes() -> ([AVFileType], [AVMediaType]) {
    let files: [AVFileType] = [.mp4, .mov, .qta, .m4v, .m4a, .mobile3GPP, .mobile3GPP2, .caf, .wav, .aiff, .aifc,
                               .amr, .mp3, .au, .ac3, .eac3, .jpg, .dng, .heic, .avci, .heif, .tif, .appleiTT,
                               .SCC, .AHAP, .dcm]
    let media: [AVMediaType] = [.audio, .muxed, .video, .timecode, .metadata]
    // Extensible string enums: the unlabelled initialiser exists beside init(rawValue:).
    _ = (AVFileType("x"), AVFileType(rawValue: "x"), AVMediaType("x"), AVMediaType(rawValue: "x"))
    return (files, media)
}

func errors(_ error: AVError) -> (Int, String) {
    let code: AVError.Code = error.code
    _ = (code, error.userInfo, error.errorUserInfo, error.localizedDescription)
    switch code {
    case .diskFull, .contentIsProtected, .fileFormatNotRecognized, .operationCancelled: break
    default: break
    }
    let thrown: Error = AVError(.decodeFailed)
    do { throw thrown } catch AVError.decodeFailed {} catch {}
    return (AVError(.unknown).errorCode, AVError.errorDomain)
}

func values(_ mapping: CMTimeMapping) {
    let mapped: CMTimeMapping = NSValue(timeMapping: mapping).timeMappingValue
    let time: CMTime = NSValue(time: .zero).timeValue
    let range: CMTimeRange = NSValue(timeRange: mapping.source).timeRangeValue
    _ = (mapped, time, range)
}

func pixelFormats(_ output: AVCaptureVideoDataOutput) -> [NSNumber] {
    return output.__availableVideoCVPixelFormatTypes
}
