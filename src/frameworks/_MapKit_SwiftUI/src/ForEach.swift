// SPDX-License-Identifier: GPL-3.0-or-later

import MapKit
import SwiftUI

extension ForEach: MapContent where Content: MapContent {
	public typealias Body = Never
	public var body: Never { fatalError("This map content has no body") }
}

extension ForEach: PrimitiveMapContent where Content: MapContent {
	func add(to list: inout MapContentList, _ traits: MapContentTraits) {
		for (offset, index) in data.indices.enumerated() {
			let id = idGenerator.makeID(data: data, index: index, offset: offset)
			var traits = traits
			traits.ids.append(AnyHashable(id))
			traits.setTag(id) // The id is a tag, which one inside of the ForEach replaces.
			list.add(content(data[index]), traits)
		}
	}
}

extension ForEach where Content: MapContent {
	@MainActor public init(_ data: Data, id: KeyPath<Data.Element, ID>, @MapContentBuilder content: @escaping (Data.Element) -> Content) {
		self = .create(data, id: id, content: content)
	}
}

extension ForEach where ID == Data.Element.ID, Content: MapContent, Data.Element: Identifiable {
	@MainActor public init(_ data: Data, @MapContentBuilder content: @escaping (Data.Element) -> Content) {
		self = .create(data, id: \.id, content: content)
	}
}

extension EnvironmentValues {
	/// Updates the map after a change of any value, for an environment that is handed on whole. Otherwise only the values
	/// that the map itself reads would count.
	func followAllValues() { dependOnAllValues() }
}
