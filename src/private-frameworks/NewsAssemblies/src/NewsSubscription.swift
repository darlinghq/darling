// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import TeaFoundation
import TeaSettings

// GUESS: Assembly conforms to BundleAssemblyType with no known registered services.
public final class Assembly: BundleAssemblyType {
	public init() {}
}

extension Settings {
	// GUESS: setting keys and default values below are inferred from symbol names.
	public struct AccessChecks {
		public static let simulateAccessToEverything = Setting<Bool>(
			"newssubscription.accessChecks.simulateAccessToEverything",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
	}

	public struct Entitlements {
		public static let simulateAmplifyUser = Setting<Bool>(
			"newssubscription.entitlements.simulateAmplifyUser",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let trialPeriodOverride = Setting<Bool>(
			"newssubscription.entitlements.trialPeriodOverride",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let entitlementsOverride = Setting<String>(
			"newssubscription.entitlements.entitlementsOverride",
			defaultValue: "",
			domain: .standard,
			access: .public
		)
		public static let simulateFamilyMember = Setting<Bool>(
			"newssubscription.entitlements.simulateFamilyMember",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let simulateServicesBundle = Setting<Bool>(
			"newssubscription.entitlements.simulateServicesBundle",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let entitlementsResultOverride = Setting<Int>(
			"newssubscription.entitlements.entitlementsResultOverride",
			defaultValue: 0,
			domain: .standard,
			access: .public
		)
		public static let cacheRecoveryAttemptDuration = Setting<Int>(
			"newssubscription.entitlements.cacheRecoveryAttemptDuration",
			defaultValue: 0,
			domain: .standard,
			access: .public
		)
		public static let simulateEntitlementCacheExpired = Setting<Bool>(
			"newssubscription.entitlements.simulateEntitlementCacheExpired",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
	}

	public struct PurchaseFlow {
		public static let simulatePurchaseFlow = Setting<Bool>(
			"newssubscription.purchaseFlow.simulatePurchaseFlow",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
	}

	public struct PaidBundleViaOffer {
		public static let mastheadPaywallEnabled = Setting<FeatureState>(
			"newssubscription.paidBundleViaOffer.mastheadPaywallEnabled",
			defaultValue: .default,
			domain: .standard,
			access: .public
		)
	}

	public struct BundleSubscriptions {
		public static let entitlementsGracePeriod = Setting<Int>(
			"newssubscription.bundleSubscriptions.entitlementsGracePeriod",
			defaultValue: 0,
			domain: .standard,
			access: .public
		)
	}

	public struct AppLaunch {
		public static let showPersonalizedAdsOnNextLaunch = Setting<Bool>(
			"newssubscription.appLaunch.showPersonalizedAdsOnNextLaunch",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let disableAppLaunchOnboarding = Setting<Bool>(
			"newssubscription.appLaunch.disableAppLaunchOnboarding",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
	}

	public struct WebAccess {
		public static let localServerIP = Setting<String>(
			"newssubscription.webAccess.localServerIP",
			defaultValue: "",
			domain: .standard,
			access: .public
		)
	}
}

extension SettingsBundle {
	// GUESS: own label and empty default groups for the upsell settings bundle.
	public static let appLaunchUpsell = SettingsBundle(label: "App Launch Upsell")
}

extension SettingActions {
	// GUESS: resets the entitlement override settings when invoked.
	public static var resetOverrideEntitlement: SettingAction {
		SettingAction("Reset Override Entitlement") { updater in
			updater.reset(setting: Settings.Entitlements.entitlementsOverride)
			updater.reset(setting: Settings.Entitlements.entitlementsResultOverride)
		}
	}
}

extension Presets {
	// GUESS: bundle subscription presets update entitlementsOverride to the preset tag.
	public struct BundleSubscriptions {
		public static let none = Preset(extends: []) { applicator in
			applicator.set(Settings.Entitlements.entitlementsOverride, to: "")
		}
		public static let iTMS5 = Preset(extends: []) { applicator in
			applicator.set(Settings.Entitlements.entitlementsOverride, to: "iTMS5")
		}
		public static let iTMS6 = Preset(extends: []) { applicator in
			applicator.set(Settings.Entitlements.entitlementsOverride, to: "iTMS6")
		}
		public static let iTMS7 = Preset(extends: []) { applicator in
			applicator.set(Settings.Entitlements.entitlementsOverride, to: "iTMS7")
		}
		public static let iTMS11 = Preset(extends: []) { applicator in
			applicator.set(Settings.Entitlements.entitlementsOverride, to: "iTMS11")
		}
	}
}
