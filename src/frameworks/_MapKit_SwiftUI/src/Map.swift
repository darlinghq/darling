// SPDX-License-Identifier: GPL-3.0-or-later

import MapKit
import SwiftUI

/// A map with markers, annotations and shapes. MKMapView shows it.
@MainActor @preconcurrency
public struct Map<Content: View>: View {
	let content: Content
	@MainActor @preconcurrency public var body: some View { content }
}

// A scope connects a map with controls outside of it, which Darling does not have, so it is ignored.
extension Map {
	@MainActor @preconcurrency public init<C>(
		bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C
	) where Content == MapContentView<Never, C>, C: MapContent {
		self.content = MapContentView<Never, C>(.automatic, bounds, interactionModes, nil, content())
	}

	@MainActor @preconcurrency public init(
		bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil
	) where Content == MapContentView<Never, EmptyMapContent> {
		self.content = MapContentView<Never, EmptyMapContent>(.automatic, bounds, interactionModes, nil, EmptyMapContent())
	}

	@MainActor @preconcurrency public init<SelectedValue, C>(
		bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C
	) where Content == MapContentView<SelectedValue, C>, SelectedValue: Hashable, C: MapContent {
		self.content = MapContentView(.automatic, bounds, interactionModes, selection, content())
	}

	@MainActor @preconcurrency public init<SelectedValue>(
		bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil
	) where Content == MapContentView<SelectedValue, EmptyMapContent>, SelectedValue: Hashable {
		self.content = MapContentView(.automatic, bounds, interactionModes, selection, EmptyMapContent())
	}

	@MainActor @preconcurrency public init<C>(
		initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C
	) where Content == MapContentView<Never, C>, C: MapContent {
		self.content = MapContentView<Never, C>(.initial(initialPosition), bounds, interactionModes, nil, content())
	}

	@MainActor @preconcurrency public init(
		initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil
	) where Content == MapContentView<Never, EmptyMapContent> {
		self.content = MapContentView<Never, EmptyMapContent>(.initial(initialPosition), bounds, interactionModes, nil, EmptyMapContent())
	}

	@MainActor @preconcurrency public init<SelectedValue, C>(
		initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C
	) where Content == MapContentView<SelectedValue, C>, SelectedValue: Hashable, C: MapContent {
		self.content = MapContentView(.initial(initialPosition), bounds, interactionModes, selection, content())
	}

	@MainActor @preconcurrency public init<SelectedValue>(
		initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil
	) where Content == MapContentView<SelectedValue, EmptyMapContent>, SelectedValue: Hashable {
		self.content = MapContentView(.initial(initialPosition), bounds, interactionModes, selection, EmptyMapContent())
	}

	@MainActor @preconcurrency public init<C>(
		position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C
	) where Content == MapContentView<Never, C>, C: MapContent {
		self.content = MapContentView<Never, C>(.bound(position), bounds, interactionModes, nil, content())
	}

	@MainActor @preconcurrency public init(
		position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil
	) where Content == MapContentView<Never, EmptyMapContent> {
		self.content = MapContentView<Never, EmptyMapContent>(.bound(position), bounds, interactionModes, nil, EmptyMapContent())
	}

	@MainActor @preconcurrency public init<SelectedValue, C>(
		position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C
	) where Content == MapContentView<SelectedValue, C>, SelectedValue: Hashable, C: MapContent {
		self.content = MapContentView(.bound(position), bounds, interactionModes, selection, content())
	}

	@MainActor @preconcurrency public init<SelectedValue>(
		position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil
	) where Content == MapContentView<SelectedValue, EmptyMapContent>, SelectedValue: Hashable {
		self.content = MapContentView(.bound(position), bounds, interactionModes, selection, EmptyMapContent())
	}
}

/// The view of a map with content.
@MainActor @preconcurrency
public struct MapContentView<SelectionValue: Hashable, Content: MapContent>: View {
	enum Position {
		case automatic, initial(MapCameraPosition), bound(Binding<MapCameraPosition>)
	}

	let position: Position
	let bounds: MapCameraBounds?
	let modes: MapInteractionModes
	let selection: Binding<SelectionValue?>?
	let content: Content
	@Environment(\.self) private var environment

	init(_ position: Position, _ bounds: MapCameraBounds?, _ modes: MapInteractionModes, _ selection: Binding<SelectionValue?>?, _ content: Content) {
		self.position = position
		self.bounds = bounds
		self.modes = modes
		self.selection = selection
		self.content = content
	}

	@MainActor @preconcurrency public var body: some View {
		var list = MapContentList()
		list.add(content, MapContentTraits(selectionType: selection == nil ? nil : SelectionValue.self))
		let current: MapCameraPosition = switch position {
		case .automatic: .automatic
		case .initial(let position): position
		case .bound(let position): position.wrappedValue
		}
		var setPosition: ((MapCameraPosition) -> Void)?
		if case .bound(let position) = position { setPosition = { position.wrappedValue = $0 } }
		return MapHost(
			position: current, setPosition: setPosition, bounds: bounds, modes: modes, list: list, environment: environment,
			selection: selection.map { selection in
				MapHost.Selection(get: { selection.wrappedValue.map { AnyHashable($0) } }) { selection.wrappedValue = $0?.base as? SelectionValue }
			})
	}
}
