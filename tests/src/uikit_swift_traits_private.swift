// Copyright (C) 2026 Lubos Dolezel
//
// The presentation context trait, which the macOS SDK does not declare, so this only compiles for Darling.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

MainActor.assumeIsolated {
    let context = _UIUserInterfacePresentationSemanticContext(rawValue: 1)!
    let none = UITraitCollection()
    let first = none.modifyingTraits {
        check($0._presentationSemanticContext == .unspecified, "default")
        $0._presentationSemanticContext = context
        check($0._presentationSemanticContext == context, "value")
    }
    let second = none.modifyingTraits { $0._presentationSemanticContext = context }
    check(first.changedTraits(from: none).count == 1, "changed")
    check(second.changedTraits(from: first).isEmpty, "same value")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
