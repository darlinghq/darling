// Copyright (C) 2026 Darling Developers
//
// ParametricImmersiveAssetInfo stub contract: non-parametric assets report false from
// isParametricImmersive(asset:) and init(asset:computeFormatDescription:) throws on Darling
// (no APMP backend). Only public SDK API is used, so this also compiles against the macOS 26 SDK.
// Build on a Mac: swiftc -o immersivemediasupport_stub immersivemediasupport_stub.swift

import AVFoundation
import CoreMedia
import Darwin
import Dispatch
import Foundation
import ImmersiveMediaSupport

private func fail(_ message: String) -> Never {
    fputs("FAIL: \(message)\n", stderr)
    exit(1)
}

// Compile-time check that ParametricImmersiveAssetInfo and its overridable members are open.
private final class CustomImmersiveInfo: ParametricImmersiveAssetInfo {
    override var requiredFormatDescription: CMFormatDescription? { nil }
    override class func isParametricImmersive(asset: AVURLAsset) async -> Bool { false }
}
_ = CustomImmersiveInfo.self

// Type-check and link the public property getter dispatch thunk.
private func readFormatDescription(_ info: ParametricImmersiveAssetInfo) -> CMFormatDescription? {
    info.requiredFormatDescription
}
_ = readFormatDescription

let url = URL(fileURLWithPath: "/nonexistent.mp4")
// Upcast to Optional so this builds against both Darling's unaudited AVURLAsset header and the macOS SDK.
guard let asset = AVURLAsset(url: url) as AVURLAsset? else {
    fail("AVURLAsset(url:) returned nil")
}

let done = DispatchSemaphore(value: 0)
Task {
    let isParametric = await ParametricImmersiveAssetInfo.isParametricImmersive(asset: asset)
    if isParametric {
        fail("isParametricImmersive(asset:) should be false for a nonexistent non-parametric asset")
    }

    for (label, call) in [
        ("computeFormatDescription: true", { try await ParametricImmersiveAssetInfo(asset: asset, computeFormatDescription: true) }),
        ("computeFormatDescription: false", { try await ParametricImmersiveAssetInfo(asset: asset, computeFormatDescription: false) }),
        ("default computeFormatDescription", { try await ParametricImmersiveAssetInfo(asset: asset) }),
    ] as [(String, () async throws -> ParametricImmersiveAssetInfo)] {
        var threw = false
        do {
            let info = try await call()
            _ = readFormatDescription(info)
        } catch {
            threw = true
        }
        if !threw {
            fail("init(\(label)) should throw on Darling")
        }
    }

    done.signal()
}

if done.wait(timeout: .now() + 10) == .timedOut {
    fail("async ParametricImmersiveAssetInfo checks timed out")
}

print("PASS")
