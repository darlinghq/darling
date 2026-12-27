// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The feature flags that the Mail app reads: Darling has none of these features, so each is off.
// Prints PASS when everything holds; the exit code is the number of failed checks.

import Foundation
import MailSupport

@main
struct MailFeatureFlagTest {
    static func main() {
        var failures: Int32 = 0
        for flag in [MailFeatureFlag.quickReply, .dropToChangeCategories] where flag.isEnabled {
            print("FAIL \(flag) is on")
            failures += 1
        }
        if MailFeatureFlag.quickReply == .dropToChangeCategories {
            print("FAIL the flags are equal")
            failures += 1
        }
        print(failures == 0 ? "PASS" : "FAIL")
        exit(failures)
    }
}
