// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// What starts the Games app. Bootstrapping needs Apple's services, so no BootstrapResult is ever made.

import Foundation
import JetEngine
import Observation
import SwiftUI
import AppKit
import _JetEngine_SwiftUI
import GameStoreKitShims
import JetEngineShims

public struct Bootstrap {
	public init(
		bagProfile: Bag.Profile, bagOfflinePolicy: BagOfflinePolicy?, appStateControllerFactory: AppStateControllerFactory,
		targetType: ASKBootstrapV2.TargetType, objectGraphName: String, tokenServiceClient: String,
		processTreatmentNamespace: String?,
		prerequisites: @escaping (BaseObjectGraph) async throws -> [JSStack.Prerequisite], jetpackURL: URL?,
		languageSource: LanguageSource?
	) {
		logStub("Bootstrap")
	}
}

public struct BootstrapResult {
	public let objectGraph: BaseObjectGraph
	public let metricsPipelineTransformer: MetricsPipelineTransformer
}

public struct TabsInfoProvider {
	public init(
		tabsBagKey: AMSBagKey, defaultTabIdentifiers: [StoreTab.Identifier], fallbackTabs: [StoreTab],
		overrideTabs: @escaping (BaseObjectGraph, [StoreTab]) -> [StoreTab],
		tabsToFlowActionsConverter: @escaping (BaseObjectGraph, [StoreTab]) -> [FlowAction]
	) {
		logStub("TabsInfoProvider")
	}
}

// There is no bag to list tabs, and no flow to be in.

public final class FlowAuthorityProvider: Observation.Observable {
	public var flowAuthority: FlowAuthority<FlowAction>?
	public var tabs: [StoreTab] { [] }

	init() {}
}

public enum GameObjectGraphBuilder {
	public static func frameworkObjects(metricsPipelineTransformer: MetricsPipelineTransformer) -> BaseObjectGraph {
		BaseObjectGraph(
			name: "GameStoreKit",
			Dependency(satisfying: MetricsPipelineTransformer.self, with: metricsPipelineTransformer))
	}

	public static func playerDependentMetricsPipelineDependencies(
		player: Player, bootstrapResult: BootstrapResult, metricsPipelineTransformer: MetricsPipelineTransformer
	) -> BaseObjectGraph {
		bootstrapResult.objectGraph
			.adding(dependency: Dependency(satisfying: Player.self, with: player))
			.adding(dependency: Dependency(satisfying: MetricsPipelineTransformer.self, with: metricsPipelineTransformer))
	}

	// Nothing is added to the dispatcher, so it answers that every action is unsupported.
	public static func actionDispatcher<Graph: BaseObjectGraph>(
		following: Binding<FlowAuthority<FlowAction>>, window: NSWindow?
	) -> ActionDispatcher<Graph> {
		logStub("GameObjectGraphBuilder.actionDispatcher")
		return ActionDispatcher()
	}

	public static func intentDispatcher() async throws -> IntentDispatcher {
		logStub("GameObjectGraphBuilder.intentDispatcher")
		throw Unavailable(what: "The intent dispatcher")
	}
}
