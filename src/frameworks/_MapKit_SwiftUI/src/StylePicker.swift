// SPDX-License-Identifier: GPL-3.0-or-later

#if MAPKIT_UIKIT
	import MapKit
	import SwiftUI

	// GUESS: this picker is not documented. The names say what the options are; how it looks and what the options of the
	// Maps app contain is ours.

	/// Chooses the style of a map view.
	public struct MapStylePicker: View {
		public struct Option {
			let title: String
			let style: MapStyle
			var showsTrafficToggle = false
			var showsLabelsToggle = false

			public static func standard(style: MapStyle, showTrafficToggle: Bool) -> Option {
				Option(title: "Standard", style: style, showsTrafficToggle: showTrafficToggle)
			}

			public static func satellite(style: MapStyle, showTrafficToggle: Bool, showLabelsToggle: Bool) -> Option {
				Option(title: "Satellite", style: style, showsTrafficToggle: showTrafficToggle, showsLabelsToggle: showLabelsToggle)
			}

			public static var mapsAppExplore: Option { Option(title: "Explore", style: .standard(elevation: .realistic)) }
			public static var mapsAppDriving: Option { Option(title: "Driving", style: .standard(showsTraffic: true), showsTrafficToggle: true) }
			public static var mapsAppTransit: Option { Option(title: "Transit", style: .standard(emphasis: .muted)) }
			public static var mapsAppSatellite: Option {
				Option(title: "Satellite", style: .hybrid(elevation: .realistic), showsTrafficToggle: true, showsLabelsToggle: true)
			}
		}

		let options: [Option]
		let mapView: MKMapView
		@State private var chosen = 0
		@State private var traffic = false
		@State private var labels = true

		public init(options: [Option], mapView: MKMapView) {
			self.options = options
			self.mapView = mapView
		}

		public var body: some View {
			VStack(alignment: .leading) {
				ForEach(options.indices, id: \.self) { index in
					Button { choose(index) } label: { Text(verbatim: (index == chosen ? "\u{2713} " : "") + options[index].title) }
				}
				if options.indices.contains(chosen) {
					if options[chosen].showsTrafficToggle {
						Toggle("Traffic", isOn: Binding(get: { traffic }, set: { traffic = $0; apply(traffic: $0, labels: labels) }))
					}
					if options[chosen].showsLabelsToggle {
						Toggle("Labels", isOn: Binding(get: { labels }, set: { labels = $0; apply(traffic: traffic, labels: $0) }))
					}
				}
			}
		}

		private func choose(_ index: Int) {
			chosen = index
			let configuration = options[index].style.configuration
			traffic = (configuration as? MKStandardMapConfiguration)?.showsTraffic ?? (configuration as? MKHybridMapConfiguration)?.showsTraffic ?? false
			labels = !(configuration is MKImageryMapConfiguration)
			apply(index, traffic: traffic, labels: labels)
		}

		private func apply(traffic: Bool, labels: Bool) { apply(chosen, traffic: traffic, labels: labels) }

		private func apply(_ index: Int, traffic: Bool, labels: Bool) {
			let configuration = options[index].style.configuration
			switch configuration {
			case let standard as MKStandardMapConfiguration: standard.showsTraffic = traffic
			case let hybrid as MKHybridMapConfiguration where labels: hybrid.showsTraffic = traffic
			case is MKHybridMapConfiguration, is MKImageryMapConfiguration:
				if labels {
					let hybrid = MKHybridMapConfiguration(elevationStyle: configuration.elevationStyle)
					hybrid.showsTraffic = traffic
					mapView.preferredConfiguration = hybrid
				} else {
					mapView.preferredConfiguration = MKImageryMapConfiguration(elevationStyle: configuration.elevationStyle)
				}
				return
			default: break
			}
			mapView.preferredConfiguration = configuration
		}
	}
#endif
