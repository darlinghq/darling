// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Actions, intents, metrics events and deep links. Nothing is performed and nothing is sent anywhere.
// No imported name shows a superclass. That FlowAction and BlankAction are Actions and ClickMetricsEvent is a
// MetricsEvent are GUESSES (PROVENANCE.md).

import Foundation
import JetEngine
import SwiftUI
import _JetEngine_SwiftUI
import GameStoreKitShims

public class Artwork {
	init() {}
}

open class Action: ActionModel, Identifiable {
	public let id: AnyHashable

	init(id: AnyHashable?) {
		self.id = id ?? AnyHashable(UUID())
	}
}

open class FlowAction: Action, FlowActionModel {
	public enum Destination {
		case games(Any)
	}

	public init(
		id: AnyHashable?, title: String?, artwork: Artwork?, page: FlowPage, url: URL?, referrerUrl: String?,
		referrerData: ReferrerData?, pageData: Any?, actionMetrics: ActionMetrics,
		presentationContext: FlowPresentationContext, animationBehavior: FlowAnimationBehavior, origin: FlowOrigin,
		presentationStyle: ASKActionPresentationStyle, presentation: FlowActionPresentation, options: FlowActionOptions?
	) {
		super.init(id: id)
	}
}

open class BlankAction: Action {
	public init(
		id: AnyHashable?, title: String?, artwork: Artwork?, presentationStyle: ASKActionPresentationStyle,
		actionMetrics: ActionMetrics, impressionMetrics: ImpressionMetrics?
	) {
		super.init(id: id)
	}
}

public struct PresentPromptAction: ActionModel {
	public static func appLaunch() -> PresentPromptAction { PresentPromptAction() }
}

public struct ResetRequestReviewPropertiesIfNeededAction: ActionModel {
	public static func appLaunch(actionMetrics: ActionMetrics) -> ResetRequestReviewPropertiesIfNeededAction {
		ResetRequestReviewPropertiesIfNeededAction()
	}
}

public struct FlowFullScreenCoverAuthority<Action> {
	public init() {}
}

// The object graph as the generic parameter, and FlowAction as what is performed, are GUESSES.
public struct FullScreenCoverFlowActionImplementation<ObjectGraph>: ActionImplementation {
	public init(following: Binding<FlowFullScreenCoverAuthority<FlowAction>>) {}

	public func perform(_ action: FlowAction, asPartOf graph: ObjectGraph) -> Promise<ActionOutcome> {
		logStub("FullScreenCoverFlowActionImplementation.perform")
		return Promise(value: .unsupported)
	}
}

public struct FullScreenCoverFlowBackActionImplementation<ObjectGraph>: ActionImplementation {
	public init(following: Binding<FlowFullScreenCoverAuthority<FlowAction>>) {}

	public func perform(_ action: FlowAction, asPartOf graph: ObjectGraph) -> Promise<ActionOutcome> {
		logStub("FullScreenCoverFlowBackActionImplementation.perform")
		return Promise(value: .unsupported)
	}
}

public enum ActionDispatcherFactory {
	// Nothing is added to the dispatcher, so it answers that every action is unsupported.
	public static func mainActionDispatcher<A: FlowActionModel & Identifiable>(
		following: Binding<FlowAuthority<A>>
	) -> ActionDispatcher<BaseObjectGraph> {
		logStub("ActionDispatcherFactory.mainActionDispatcher")
		return ActionDispatcher()
	}
}

public struct DeepLinkWithReferrerIntent: DeepLinkIntentModel {}

public struct GSKDeepLinkWithReferrerIntent: DeepLinkIntentModel {
	let deepLink: DeepLink

	public init(with deepLink: DeepLink) {
		self.deepLink = deepLink
	}
}

public enum NativeIntentDispatchableKinds: IntentKindTable {}

// No script runs, so nothing is dispatched to native code.
public final class JSNativeIntentDispatcher<Kinds> {
	public var objectGraph: BaseObjectGraph?

	init() {}
}

public func makeJSNativeIntentDispatcher() -> JSNativeIntentDispatcher<NativeIntentDispatchableKinds> {
	JSNativeIntentDispatcher()
}

// Prerequisite has no values, so the list can only be empty.
public func makeGamesPrerequisites(
	objectGraph: BaseObjectGraph, jsNativeIntentDispatcher: JSNativeIntentDispatcher<NativeIntentDispatchableKinds>
) async throws -> [JSStack.Prerequisite] {
	logStub("makeGamesPrerequisites")
	return []
}

extension DeepLink {
	private static let referrerKindKey = "GameStoreKit.referrerKind"

	public var referrerKind: ReferrerData.Kind? {
		get { attributes[DeepLink.referrerKindKey] as? ReferrerData.Kind }
		set { attributes[DeepLink.referrerKindKey] = newValue }
	}
}

open class MetricsEvent {
	public var metricsData: MetricsData

	init(fields: [String: Any]) {
		metricsData = MetricsData(fields: fields)
	}
}

open class ClickMetricsEvent: MetricsEvent {
	// The field names are ours.
	public init(
		targetType: String, targetId: String, including: Set<MetricsFieldInclusionRequest>,
		excluding: Set<MetricsFieldExclusionRequest>, eventFields: [String: Any]
	) {
		super.init(fields: eventFields.merging(["targetType": targetType, "targetId": targetId]) { $1 })
	}
}

public class MetricsActivity {
	private static let process = MetricsActivity()
	private var referrer: ReferrerData?

	public static var current: MetricsActivity { process }

	init() {}

	public func setReferrerData(_ data: ReferrerData) {
		referrer = data
	}
}

public final class MetricsPipelineTransformer {
	init() {}

	public func copy() -> MetricsPipelineTransformer { MetricsPipelineTransformer() }
}

// No link is ever pending: nothing here hands one to the manager, and an activity it is given is not taken.
public final class AppDeepLinkManager {
	public struct DeepLinkItem: Equatable {
		public let deepLink: DeepLink
		let id = UUID()

		public static func == (lhs: DeepLinkItem, rhs: DeepLinkItem) -> Bool { lhs.id == rhs.id }
	}

	public struct ActionMetricsData: Equatable {
		public let actionType: String
		public let targetType: String
		public let pageType: String
		public let targetId: String
	}

	private static let process = AppDeepLinkManager()

	public static var shared: AppDeepLinkManager { process }

	public var pendingDeepLink: DeepLinkItem? { nil }
	public var pendingActionMetricsData: [ActionMetricsData]? { nil }

	init() {}

	public func pendingUserActivity(_ activity: NSUserActivity) -> Bool {
		logStub("AppDeepLinkManager.pendingUserActivity")
		return false
	}

	public func handleDeepLink() async -> Bool {
		logStub("AppDeepLinkManager.handleDeepLink")
		return false
	}

	public func resetPendingDeepLink() {}

	public func resetPendingActionMetricsData() {}
}

public struct SpotlightSearchIndexer {
	public static func gameDeepLink(from activity: NSUserActivity) -> DeepLink? {
		logStub("SpotlightSearchIndexer.gameDeepLink")
		return nil
	}

	public static func refreshDaemonIndex(objectGraph: BaseObjectGraph) async {
		logStub("SpotlightSearchIndexer.refreshDaemonIndex")
	}
}
