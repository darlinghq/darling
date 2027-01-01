// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The views of the Games app. What would need the store or an account says so, in our own words, and the
// application's content that depends on them is never built.

import AppKit
import Foundation
import JetEngine
import SwiftUI
import _JetEngine_SwiftUI

private struct NotAvailable: View {
	let name: String

	var body: some View {
		logStub(name)
		return Text("Games is not available in Darling.").padding()
	}
}

// What artwork these describe is not known.
public struct AppIconProtocol: MediaArtworkProtocol {
	public init() {}
}

public struct ContactAvatarProtocol: MediaArtworkProtocol {
	public init() {}
}

public struct PlayerMonogramProtocol: MediaArtworkProtocol {
	public init() {}
}

public struct ThreeDimensionalAppIconProtocol: MediaArtworkProtocol {
	public init(objectGraph: BaseObjectGraph) {}
}

public struct DefaultBootstrapLoadingView: View {
	public var body: some View { EmptyView() }
}

public struct DefaultBootstrapErrorView: View {
	public var body: some View { NotAvailable(name: "DefaultBootstrapErrorView") }
}

// contentBuilder is never called: there is no BootstrapResult to give it.
public struct BootstrapView<Content, Loading, Failure>: View {
	private let isBootstrapping: Binding<Bool>

	public var body: some View {
		NotAvailable(name: "BootstrapView").onAppear { isBootstrapping.wrappedValue = false }
	}

	public func with(rootViewController: NSViewController?) -> BootstrapView<Content, Loading, Failure> {
		logStub("BootstrapView.with")
		return self
	}

	public init(
		bootstrap: Bootstrap, contentBuilder: @escaping (BootstrapResult) -> Content, isBootstrapping: Binding<Bool>
	) where Loading == DefaultBootstrapLoadingView, Failure == DefaultBootstrapErrorView {
		self.isBootstrapping = isBootstrapping
	}
}

public struct AppView<Content>: View {
	public init(
		bootstrapResult: BootstrapResult, tabsInfoProvider: TabsInfoProvider,
		customDependencies: @escaping () -> BaseObjectGraph, content: @escaping (BootstrapResult) -> Content
	) {}

	public var body: some View { NotAvailable(name: "AppView") }
}

// The flow would sign the player in before it shows content, and no one is signed in.
public struct ImpedimentFlowView<Content, Placeholder>: View {
	public var body: some View { NotAvailable(name: "ImpedimentFlowView") }

	public init(
		objectGraph: BaseObjectGraph, window: NSWindow?, config: ImpedimentFlowConfig, inAppSettings: GamesSettings?,
		content: @escaping (Player) -> Content
	) where Placeholder == EmptyView {}
}

public struct GamesSettingsList: View {
	public init(settings: GamesSettings) {}

	public var body: some View { NotAvailable(name: "GamesSettingsList") }
}

public struct MacGameControllerInputHUDView: View {
	public init() {}

	public var body: some View {
		logStub("MacGameControllerInputHUDView")
		return EmptyView()
	}
}

public struct ViewControllerAdaptor {
	let viewController: NSViewController

	public init(viewController: NSViewController) {
		self.viewController = viewController
	}
}

public enum DestinationViewFactory {
	public static func makeView(for destination: FlowAction.Destination, objectGraph: BaseObjectGraph) -> some View {
		NotAvailable(name: "DestinationViewFactory.makeView")
	}
}

extension FlowDestination {
	public func callAsFunction(asPartOf graph: BaseObjectGraph, namespace: Namespace.ID?) -> some View {
		NotAvailable(name: "FlowDestination")
	}
}

public func makeDebugMetricsView() -> some View {
	logStub("makeDebugMetricsView")
	return EmptyView()
}

// Each leaves the view as it is.
extension View {
	private func unchanged(_ name: String) -> Self {
		logStub(name)
		return self
	}

	public func withDebugNotificationView() -> some View { unchanged("withDebugNotificationView") }

	public func withGameControllerInputHUD(using graph: BaseObjectGraph) -> some View {
		unchanged("withGameControllerInputHUD")
	}

	public func backgroundTheme(_ style: BackgroundThemeStyle) -> some View { unchanged("backgroundTheme") }

	public func registerGamesPPTs() -> some View { unchanged("registerGamesPPTs") }

	public func componentContentBuilder(with graph: BaseObjectGraph, namespace: Namespace.ID) -> some View {
		unchanged("componentContentBuilder")
	}

	public func withDebugMetricsOverlay(using graph: BaseObjectGraph) -> some View {
		unchanged("withDebugMetricsOverlay")
	}

	public func videoPlaybackCoordinator(objectGraph: BaseObjectGraph) -> some View {
		unchanged("videoPlaybackCoordinator")
	}

	public func providePageContextMetrics() -> some View { unchanged("providePageContextMetrics") }

	public func gameControllerTabNavigation(
		objectGraph: BaseObjectGraph, flowAuthorityProvider: FlowAuthorityProvider
	) -> some View {
		unchanged("gameControllerTabNavigation")
	}

	public func withInternalSettingsGesture(using graph: BaseObjectGraph) -> some View {
		unchanged("withInternalSettingsGesture")
	}

	public func gameControllerTabOcclusionReporting() -> some View { unchanged("gameControllerTabOcclusionReporting") }
}
