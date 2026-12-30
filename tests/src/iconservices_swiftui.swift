// Behaviour and export test for _IconServices_SwiftUI.
import CoreGraphics
import Darwin
import Foundation
import IconServicesShims
import SwiftUI
import _IconServices_SwiftUI

var failures = 0
func check(_ ok: Bool, _ msg: String) {
    if !ok {
        print("FAIL: \(msg)")
        failures += 1
    }
}

final class EmptyIcon: ISIcon {
    override func cgImage(forDescriptor descriptor: ISImageDescriptor) -> CGImage? {
        nil
    }
}

final class FakeIcon: ISIcon {
    let image: CGImage
    var sawDescriptor: ISImageDescriptor?
    var calls = 0

    init(image: CGImage) {
        self.image = image
        super.init()
    }

    override func cgImage(forDescriptor descriptor: ISImageDescriptor) -> CGImage? {
        calls += 1
        sawDescriptor = descriptor
        return image
    }
}

func makeTestCGImage() -> CGImage {
    let colorSpace = CGColorSpaceCreateDeviceRGB()
    let ctx = CGContext(
        data: nil,
        width: 2,
        height: 2,
        bitsPerComponent: 8,
        bytesPerRow: 8,
        space: colorSpace,
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
    )!
    return ctx.makeImage()!
}

@MainActor
func exercise() {
    let emptyIcon = EmptyIcon()
    var sawEmpty = false
    let emptyView = AsyncIconImage(icon: emptyIcon, descriptor: nil, transaction: Transaction()) { phase -> Text in
        if case .empty = phase { sawEmpty = true }
        check(phase.image == nil && phase.error == nil, "empty phase has nil image and error")
        return Text("empty")
    }
    _ = emptyView.body
    check(sawEmpty, "icon returning nil produces .empty phase")

    let fake = FakeIcon(image: makeTestCGImage())
    let desc = ISImageDescriptor()
    var sawSuccess = false
    let successView = AsyncIconImage(icon: fake, descriptor: desc, transaction: Transaction()) { phase -> Text in
        if case .success(let img) = phase {
            sawSuccess = true
            _ = img
        }
        check(phase.image != nil && phase.error == nil, "success phase carries image")
        return Text("ok")
    }
    _ = successView.body
    check(sawSuccess, "CGImage-backed icon produces .success phase")
    check(fake.sawDescriptor === desc, "explicit descriptor was forwarded")

    let fakeDefault = FakeIcon(image: makeTestCGImage())
    let defaultImageView = AsyncIconImage(icon: fakeDefault, descriptor: nil)
    _ = defaultImageView.body
    check(fakeDefault.calls == 1 && fakeDefault.sawDescriptor != nil, "default init queries icon with fallback descriptor")

    let failed = AsyncIconImagePhase.failure(NSError(domain: "test", code: 1))
    check(failed.image == nil && failed.error != nil, "failure phase carries error")
}

@main
struct Main {
    @MainActor static func main() {
        exercise()
        print(failures == 0 ? "PASS" : "FAIL: \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
