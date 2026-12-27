// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Support for an application's intents.
// GUESS (all behaviour here): the framework is private and undocumented; only the signatures are known.

import AppIntents
import AppKit
import Foundation
import RemindersAppIntentsShim

extension REMStore: @retroactive @unchecked Sendable {}

public enum AppIntentsDependencyKey: Hashable, Sendable {
    case remStore
}

// GUESS: for classes only, which the names do not say.
public protocol IntentPerforming: AnyObject {}

open class REMStoreIntentPerformer: IntentPerforming {
    let store: REMStore

    public init(store: REMStore) {
        self.store = store
    }
}

extension AppDependencyManager {
    public func ttrAdd(dependency store: REMStore) {
        add(key: AppIntentsDependencyKey.remStore, dependency: store)
    }

    // Nothing can ask anything of a performer. The argument is not read, as whether the protocol is for classes only,
    // which decides how it is passed, is not known.
    public func ttrAdd(dependency: any IntentPerforming) {}
}

public enum RemindersAppIntentCategory {
    case publicAppIntent
}

extension AppIntent {
    // Darling collects no analytics.
    public func postAnalytics(category: RemindersAppIntentCategory) {}
}

// Not for classes only: a struct conforms on macOS. Darling has no IntentDonationManager to donate to.
public protocol IntentDonationPublishing {}

public final class AppIntentInteractionPublisher {
    public init(donationManager: any IntentDonationPublishing) {}
}

public struct AppIntentInteractionToken {}

public final class UpdateReminderAppIntentInteraction {}

extension URL {
    public func open() {
        NSWorkspace.shared.open(self)
    }
}
