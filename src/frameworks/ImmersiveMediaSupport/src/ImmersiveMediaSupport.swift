import AVFoundation
import CoreMedia
import Foundation

// Darling has no Apple Immersive Video / Apple Projected Media Profile (APMP) backend.
// ParametricImmersiveAssetInfo reports assets as non-parametric and throws an unsupported
// error when asked to construct parametric asset metadata.
open class ParametricImmersiveAssetInfo {
    open var requiredFormatDescription: CMFormatDescription? {
        nil
    }

    public init(asset: AVURLAsset, computeFormatDescription: Bool = true) async throws {
        throw NSError(
            domain: "com.apple.ImmersiveMediaSupport",
            code: -1,
            userInfo: [
                NSLocalizedDescriptionKey: "Parametric immersive media is not supported on Darling",
            ]
        )
    }

    open class func isParametricImmersive(asset: AVURLAsset) async -> Bool {
        false
    }
}
