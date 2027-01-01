// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// What PodcastsUI adds to the types of other frameworks.

import Combine
import Foundation
import JetEngine
import PodcastsFoundation
import PodcastsUIShims
import SwiftUI
import UIKit
import os

extension ArtworkModel {
	public var preferredRequest: ArtworkRequest {
		logStub("ArtworkModel.preferredRequest")
		return ArtworkRequest()
	}

	public func config(
		_ size: CGSize, mode: UIView.ContentMode, format: ArtworkFormat?, crop: CropCode?, retainAspectRatio: Bool
	) -> LegacyArtworkLoaderConfig {
		logStub("ArtworkModel.config")
		return LegacyArtworkLoaderConfig()
	}
}

extension ArtworkRequest {
	public init(
		model: ArtworkModel, targetSize: CGSize, contentMode: SwiftUI.ContentMode, displayScale: CGFloat,
		retainAspectRatio: Bool, cropCodeOverride: CropCode?, destination: ArtworkRequest.Destination,
		effects: [ArtworkRequest.Effect], trace: Trace?
	) {
		logStub("ArtworkRequest.init")
		self.init()
	}
}

extension RestrictionsController {
	// No alert is shown, so the presentation is reported as not made and no choice is reported.
	public func presentAlertIfNeeded(
		_ intent: PUIRestrictionsIntent, presentationCompletion: ((Bool) -> Void)?,
		actionCompletion: ((RestrictionsController.ExplicitContentState) -> Void)?
	) {
		logStub("RestrictionsController.presentAlertIfNeeded")
		presentationCompletion?(false)
	}
}

extension EpisodeUnavailableReason {
	public enum Translator {
		public static func episodeUnavailableReason(for error: Error) -> EpisodeUnavailableReason {
			logStub("EpisodeUnavailableReason.Translator.episodeUnavailableReason(for:)")
			return .unknown
		}
	}
}

extension OSSignposter {
	public static var bootstrap: OSSignposter { OSSignposter(subsystem: "org.darlinghq.PodcastsUI", category: "bootstrap") }
}

extension Publisher {
	// No render events are collected: the publisher passes on as it is.
	public func emitPageRenderResourceEvents(using controller: PageRenderController?, onScreen: Bool) -> some Publisher {
		logStub("Publisher.emitPageRenderResourceEvents")
		return self
	}
}

extension ShapeStyle where Self == AnyShapeStyle {
	public static var vibrantSecondary: some ShapeStyle { AnyShapeStyle(Color.secondary) }
}

extension Font {
	public static var subhead: Font { .subheadline }
}

extension Dependency {
	// GUESS from the signature: A is the part at path of the B that the asking graph holds. Without a B there is no A.
	public init<A, B>(aliasing type: A.Type, with path: KeyPath<B, A>) {
		self.init(satisfying: type, resolving: { $0.optional(B.self)?[keyPath: path] })
	}
}

extension BaseObjectGraph {
	public func satisfying<A>(_ type: A.Type, with factory: @escaping (BaseObjectGraph) throws -> A) throws -> Self {
		adding(dependency: Dependency(satisfying: type, with: try factory(self)))
	}

	public func satisfying<A>(_ type: A.Type, with value: A) -> Self {
		adding(dependency: Dependency(satisfying: type, with: value))
	}

	// Stub: no imported name registers by name, so the name is ignored and the registration of the type answers.
	public func inject<A: NamedDependency>(_ type: A.Type, named name: A.Name) -> A {
		logStub("BaseObjectGraph.inject(_:named:)")
		return inject(type)
	}
}

// The names of the fields are ours. Events are built and never sent.
private func eventFields(_ fields: [String: Any], _ more: [String: Any?]) -> [String: Any] {
	fields.merging(more.compactMapValues { $0 }) { $1 }
}

extension MetricsData {
	public static func clickData(
		targetID: MetricsTargetID, targetType: MetricsTargetType, actionType: MetricsActionType?,
		actionContext: MetricsActionContext?, actionResult: MetricsActionResult?, actionURL: URL?, fields: [String: Any],
		configuration: MetricsDataConfiguration
	) -> MetricsData {
		MetricsData(fields: eventFields(fields, [
			"targetId": targetID.rawValue, "targetType": targetType.rawValue, "actionType": actionType?.rawValue,
			"actionContext": actionContext?.rawValue, "actionResult": actionResult?.rawValue, "actionUrl": actionURL,
		]))
	}

	// Nothing here provides fields on request.
	public func withIncludingFields(_ requests: Set<MetricsFieldInclusionRequest>) -> MetricsData {
		logStub("MetricsData.withIncludingFields")
		return self
	}
}

extension PageMetrics.Instruction {
	public static func impressions(fields: [String: Any], configuration: MetricsDataConfiguration) -> PageMetrics.Instruction {
		PageMetrics.Instruction(fields: eventFields(fields, ["eventType": "impressions"]))
	}

	public static func page(fields: [String: Any], configuration: MetricsDataConfiguration) -> PageMetrics.Instruction {
		PageMetrics.Instruction(fields: eventFields(fields, ["eventType": "page"]))
	}
}

extension ImpressionMetrics {
	public static func shelf(
		id: String, idType: MetricsIDType?, uniqueID: String?, impressionType: MetricsTargetType, name: String?
	) -> ImpressionMetrics {
		ImpressionMetrics(
			id: ImpressionMetrics.ID(element: id, parent: nil, index: 0),
			fields: eventFields([:], [
				"id": id, "idType": idType?.rawValue, "uniqueId": uniqueID, "impressionType": impressionType.rawValue,
				"name": name,
			]))
	}

	public static func shelfItem(
		id: String, idType: MetricsIDType?, uniqueID: String?, impressionType: MetricsTargetType,
		kind: MetricsContentKind?, name: String?
	) -> ImpressionMetrics {
		ImpressionMetrics(
			id: ImpressionMetrics.ID(element: id, parent: nil, index: 0),
			fields: eventFields([:], [
				"id": id, "idType": idType?.rawValue, "uniqueId": uniqueID, "impressionType": impressionType.rawValue,
				"kind": kind?.rawValue, "name": name,
			]))
	}
}

extension MetricsFieldsContext {
	public func addingValue<A>(_ value: A?, forProperty property: MetricsFieldsContext.Property<A>) -> MetricsFieldsContext {
		guard let value = value else { return self }
		var context = self
		context.addValue(value, forProperty: property)
		return context
	}
}

extension MetricsFieldsContext.Property where Value == PageContextTracker {
	public static var pageContextTracker: MetricsFieldsContext.Property<PageContextTracker> {
		MetricsFieldsContext.Property(name: "pageContextTracker")
	}
}

extension Promise {
	// No signposts are recorded. The promise is a plain unsettled one.
	public convenience init(signpost: StaticString, log: OSLog, metadata: String?, logResult: Bool) {
		logStub("Promise.init(signpost:log:metadata:logResult:)")
		self.init()
	}
}

extension OSLogger {
	public static var actions: OSLogger {
		OSLogger(subsystem: OSLogger.Subsystem(rawValue: "org.darlinghq.PodcastsUI"), category: "actions")
	}
}

extension IMPlayerItem {
	public convenience init(modelObject: MPModelPodcastEpisode, includeArtworkCatalog: Bool) {
		logStub("IMPlayerItem.init(modelObject:includeArtworkCatalog:)")
		self.init()
	}

	public var adamID: AdamID? {
		logStub("IMPlayerItem.adamID")
		return nil
	}
}

extension MTPodcastSkipDuration {
	// The raw value is shown as it is; that it counts seconds is not known.
	public var text: Text { Text(verbatim: "\(rawValue)") }
}
