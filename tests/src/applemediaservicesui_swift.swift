// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The App Store's request for a review: it must fail with an error instead of waiting or crashing.
// Prints PASS when everything holds; the exit code is the number of failed checks.

import AppKit
import AppleMediaServicesUI
import AppleMediaServicesUIShims
import Foundation

final class Bag: NSObject, AMSBagProtocol {}

@main
struct ReviewTest {
    @MainActor
    static func main() async {
        var failures: Int32 = 0
        func check(_ condition: Bool, _ line: Int = #line) {
            if !condition {
                print("FAIL line \(line)")
                failures += 1
            }
        }

        let details = ReviewLockupDetails(name: "App", itemDescription: nil, artworkURLTemplate: "https://example.com/{w}")
        check(details.name == "App" && details.itemDescription == nil)
        check(details.artworkURLTemplate == "https://example.com/{w}")
        let context = ReviewContext(
            accentColor: .red, lockupStyle: nil, lockupDetails: details, mediaTaskType: AMSMediaTaskType(rawValue: 2),
            clientInfo: nil, itemIdentifier: "1234567890", itemVersion: "1.2")
        check(context.lockupDetails === details && context.clientInfo == nil)
        check(context.itemIdentifier == "1234567890" && context.itemVersion == "1.2")

        _ = NSApplication.shared
        let window = NSWindow(contentRect: .zero, styleMask: .titled, backing: .buffered, defer: true)
        do {
            let result = try await ReviewCoordinator().presentReviewComposer(window: window, context: context, bag: Bag())
            if case .failure(let error) = result {
                check((error as? CocoaError)?.code == .featureUnsupported)
            } else {
                check(false)
            }
        } catch {
            check(false)
        }
        check(window.sheets.isEmpty)

        print(failures == 0 ? "PASS: applemediaservicesui_swift" : "FAILED \(failures)")
        exit(failures)
    }
}
