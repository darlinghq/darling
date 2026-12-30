// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation
@_exported import LinkMetadataShims

public protocol EntityPropertyWrappable {}

public protocol IntentValueVisitor {}

public protocol IntentValueConversionContext {}

public protocol AppEntityIdentifier {}

public protocol TransferableData {}

public struct DisplayRepresentation {}

public struct AppInstanceLocation {}

public struct SchemaVersion {}

public struct AppIdentifier {
	private let bundleIdentifier: String
	private let location: AppInstanceLocation?

	public init(bundleIdentifier: String, location: AppInstanceLocation?) {
		self.bundleIdentifier = bundleIdentifier
		self.location = location
	}
}

public protocol OriginIdentifiable {
	var origin: AppIdentifier { get }
}

public protocol TransferableExportable {
	var exportedContent: (any TransferableData)? { get }
}

public protocol IntentValue: EntityPropertyWrappable {
	var lnValue: LNValue? { get }
	static func canConvert(_ value: LNValue?) -> Bool
	static func acceptVisitor(_ visitor: any IntentValueVisitor)
	static func from(_ value: LNValue, context: any IntentValueConversionContext) -> Self?
}

public extension IntentValue {
	static func acceptVisitor(_ visitor: any IntentValueVisitor) {
		_ = visitor
	}
}

public protocol IntentValueOptionalWrappable: IntentValue {}

public protocol IntentValueSequenceElement: IntentValue {
	static func canConvertFrom(_ valueType: LNValueType) -> Bool
}

public protocol IntentValueTypeIdentifiable: IntentValueSequenceElement {
	static var lnValueType: LNValueType { get }
}

public extension IntentValueTypeIdentifiable {
	static func canConvert(_ value: LNValue?) -> Bool {
		_ = value
		return false
	}

	static func canConvertFrom(_ valueType: LNValueType) -> Bool {
		_ = valueType
		return false
	}
}

public protocol AppEntityTypeDescribing {
	static var typeIdentifier: String { get }
	static var bundleIdentifier: String { get }
}

public extension AppEntityTypeDescribing {
	static var lnValueType: LNValueType {
		LNValueType()
	}
}

public struct NamedProperty {
	private let identifier: String
	private let value: (any IntentValue)?

	public init<A: IntentValue>(identifier: String, value: A?) {
		self.identifier = identifier
		self.value = value
	}
}

public struct AppIntentSpecification {
	private let app: AppIdentifier
	private let actionIdentifier: String
	private let parameters: [NamedProperty]
	private let schemaVersion: SchemaVersion?

	public init(
		app: AppIdentifier,
		actionIdentifier: String,
		parameters: [NamedProperty],
		schemaVersion: SchemaVersion?
	) {
		self.app = app
		self.actionIdentifier = actionIdentifier
		self.parameters = parameters
		self.schemaVersion = schemaVersion
	}
}

public protocol AppEntityRepresentation: IntentValue, OriginIdentifiable, TransferableExportable {
	var displayRepresentation: DisplayRepresentation? { get }
	var identifier: any AppEntityIdentifier { get }
	var properties: [NamedProperty] { get }
	var isTransient: Bool { get }
}

public protocol _IdentifiableAppEntityRepresentation:
	AppEntityRepresentation,
	AppEntityTypeDescribing,
	IntentValueOptionalWrappable,
	IntentValueTypeIdentifiable {}

private struct DefaultAppEntityIdentifier: AppEntityIdentifier {}

open class CustomAppEntityRepresentationBase {
	public struct InstanceInfo {
		// Exposed so subclasses and tests can instantiate the base class.
		public init() {}
	}

	public required init(_ info: InstanceInfo) {
		_ = info
	}

	deinit {}

	open var displayRepresentation: DisplayRepresentation? { nil }
	open var identifier: any AppEntityIdentifier { DefaultAppEntityIdentifier() }
	open var properties: [NamedProperty] { [] }
	open var isTransient: Bool { false }
	open var exportedContent: (any TransferableData)? { nil }
	open var origin: AppIdentifier { AppIdentifier(bundleIdentifier: "", location: nil) }

	public final var lnValue: LNValue? { nil }

	public static func from(_ value: LNValue, context: any IntentValueConversionContext) -> Self? {
		_ = (value, context)
		return nil
	}
}
