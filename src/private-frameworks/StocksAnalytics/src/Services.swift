// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import TeaFoundation
import _AppIntents_UIKit

private struct NoInstrumentation: TrackerConfigurationType {
	var adInstrumentationEnabled: Bool { false }
}

private struct SilentHeartbeat: HeartbeatEventServiceType {}

// An execution is a stand-in with nothing to tell an intent's type by.
private struct UnknownIntentType: AppIntentExecutionTypeProviderType {
	func appIntentType(for execution: _AppIntentExecution) -> AppIntentType { .unknown }
}

// GUESS: what is registered, and that each is shared by all containers of a pool. No
// AgreedToTermsAndConditionsProvider: only the application knows what its user agreed to.
public final class Assembly: AssemblyType, BundleAssemblyType {
	public init() {}

	public func load(in container: ProxyContainer) {
		let registrations = container.public
		registrations.register((any TrackerConfigurationType).self, name: nil) { _ in NoInstrumentation() }.inScope(.singleton)
		registrations.register((any HeartbeatEventServiceType).self, name: nil) { _ in SilentHeartbeat() }.inScope(.singleton)
		registrations.register((any AppIntentExecutionTypeProviderType).self, name: nil) { _ in UnknownIntentType() }
			.inScope(.singleton)
		// It belongs to one window, so containers that share a pool do not share it.
		registrations.register(SessionObserver.self, name: nil) { _ in SessionObserver() }.inScope(.containerSingleton)
	}
}
