// SPDX-License-Identifier: GPL-3.0-or-later
// AppIntentsServices private Swift framework.

import AppIntentsServices
import Darwin
import Foundation

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

struct DummyVisitor: IntentValueVisitor {}
struct DummyContext: IntentValueConversionContext {}
struct DummyID: AppEntityIdentifier {}

final class SampleEntity: CustomAppEntityRepresentationBase, _IdentifiableAppEntityRepresentation {
	static var typeIdentifier: String { "sample.entity" }
	static var bundleIdentifier: String { "org.darlinghq.test" }

	override var isTransient: Bool { true }
	override var identifier: any AppEntityIdentifier { DummyID() }
}

// 1. Base class defaults and subclassing _IdentifiableAppEntityRepresentation
let info = CustomAppEntityRepresentationBase.InstanceInfo()
let base = CustomAppEntityRepresentationBase(info)
check(base.displayRepresentation == nil, "base displayRepresentation defaults nil")
check(base.properties.isEmpty, "base properties defaults empty")
check(!base.isTransient, "base isTransient defaults false")
check(base.exportedContent == nil, "base exportedContent defaults nil")
check(base.lnValue == nil, "base lnValue defaults nil")
_ = base.origin
_ = base.identifier

let entity = SampleEntity(info)
check(entity.displayRepresentation == nil, "displayRepresentation defaults nil")
check(entity.properties.isEmpty, "properties defaults empty")
check(entity.isTransient, "subclass overrides isTransient")
check(entity.exportedContent == nil, "exportedContent defaults nil")
check(entity.lnValue == nil, "lnValue defaults nil")
check(entity.identifier is DummyID, "subclass overrides identifier")
_ = entity.origin

let lnValue = LNValue()
let lnType = SampleEntity.lnValueType
check(type(of: lnType) == LNValueType.self, "AppEntityTypeDescribing.lnValueType returns LNValueType")
check(!SampleEntity.canConvert(lnValue), "default canConvert returns false")
check(!SampleEntity.canConvert(nil), "default canConvert(nil) returns false")
check(!SampleEntity.canConvertFrom(lnType), "default canConvertFrom returns false")
check(SampleEntity.from(lnValue, context: DummyContext()) == nil, "CustomAppEntityRepresentationBase.from returns nil")
SampleEntity.acceptVisitor(DummyVisitor())

// 2. Value types: AppIdentifier, NamedProperty, AppIntentSpecification
let appID = AppIdentifier(bundleIdentifier: "org.darlinghq.test", location: nil)
let prop = NamedProperty(identifier: "item", value: entity)
let nilProp = NamedProperty(identifier: "empty", value: SampleEntity?.none)
let spec = AppIntentSpecification(app: appID, actionIdentifier: "play", parameters: [prop, nilProp], schemaVersion: nil)
_ = spec

// 3. Direct dlsym verification of all 63 imported symbols
let expectedSymbols = [
	"$s18AppIntentsServices013_IdentifiableA20EntityRepresentationMp",
	"$s18AppIntentsServices013_IdentifiableA20EntityRepresentationPAA015IntentValueTypeD0Tb",
	"$s18AppIntentsServices013_IdentifiableA20EntityRepresentationPAA0aE14TypeDescribingTb",
	"$s18AppIntentsServices013_IdentifiableA20EntityRepresentationPAA0aeF0Tb",
	"$s18AppIntentsServices013_IdentifiableA20EntityRepresentationPAA28IntentValueOptionalWrappableTb",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC07displayF0AA07DisplayF0VSgvgTj",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC10identifierAA0aE10Identifier_pvgTj",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC10propertiesSayAA13NamedPropertyVGvgTj",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC11isTransientSbvgTj",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC12InstanceInfoVMa",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC15exportedContentAA16TransferableData_pSgvgTj",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC4from_7contextACXDSgSo7LNValueC_AA28IntentValueConversionContext_ptFZ",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC6originAA0A10IdentifierVvgTj",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseC7lnValueSo7LNValueCSgvg",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseCfd",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseCMm",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseCMn",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseCyA2C12InstanceInfoVcfc",
	"$s18AppIntentsServices06CustomA24EntityRepresentationBaseCyA2C12InstanceInfoVcfCTq",
	"$s18AppIntentsServices0A10IdentifierV06bundleD08locationACSS_AA0A16InstanceLocationVSgtcfC",
	"$s18AppIntentsServices0A10IdentifierVMa",
	"$s18AppIntentsServices0A16InstanceLocationVMa",
	"$s18AppIntentsServices0A16InstanceLocationVMn",
	"$s18AppIntentsServices0A19IntentSpecificationV3app16actionIdentifier10parameters13schemaVersionAcA0aH0V_SSSayAA13NamedPropertyVGAA06SchemaK0VSgtcfC",
	"$s18AppIntentsServices0A20EntityRepresentationMp",
	"$s18AppIntentsServices0A20EntityRepresentationP07displayE0AA07DisplayE0VSgvgTq",
	"$s18AppIntentsServices0A20EntityRepresentationP10identifierAA0aD10Identifier_pvgTq",
	"$s18AppIntentsServices0A20EntityRepresentationP10propertiesSayAA13NamedPropertyVGvgTq",
	"$s18AppIntentsServices0A20EntityRepresentationP11isTransientSbvgTq",
	"$s18AppIntentsServices0A20EntityRepresentationPAA11IntentValueTb",
	"$s18AppIntentsServices0A20EntityRepresentationPAA18OriginIdentifiableTb",
	"$s18AppIntentsServices0A20EntityRepresentationPAA22TransferableExportableTb",
	"$s18AppIntentsServices0A20EntityTypeDescribingMp",
	"$s18AppIntentsServices0A20EntityTypeDescribingP14typeIdentifierSSvgZTq",
	"$s18AppIntentsServices0A20EntityTypeDescribingP16bundleIdentifierSSvgZTq",
	"$s18AppIntentsServices0A20EntityTypeDescribingPAAE07lnValueE0So07LNValueE0CvgZ",
	"$s18AppIntentsServices11IntentValueMp",
	"$s18AppIntentsServices11IntentValueP02lnE0So7LNValueCSgvgTq",
	"$s18AppIntentsServices11IntentValueP10canConvertySbSo7LNValueCSgFZTq",
	"$s18AppIntentsServices11IntentValueP13acceptVisitoryyAA0deG0_pFZTq",
	"$s18AppIntentsServices11IntentValueP4from_7contextxSgSo7LNValueC_AA0dE17ConversionContext_ptFZTq",
	"$s18AppIntentsServices11IntentValuePAA23EntityPropertyWrappableTb",
	"$s18AppIntentsServices11IntentValuePAAE13acceptVisitoryyAA0deG0_pFZ",
	"$s18AppIntentsServices13NamedPropertyV10identifier5valueACSS_xSgtcAA11IntentValueRzlufC",
	"$s18AppIntentsServices13NamedPropertyVMa",
	"$s18AppIntentsServices13NamedPropertyVMn",
	"$s18AppIntentsServices13SchemaVersionVMa",
	"$s18AppIntentsServices13SchemaVersionVMn",
	"$s18AppIntentsServices18OriginIdentifiableMp",
	"$s18AppIntentsServices18OriginIdentifiableP6originAA0A10IdentifierVvgTq",
	"$s18AppIntentsServices22TransferableExportableMp",
	"$s18AppIntentsServices22TransferableExportableP15exportedContentAA0D4Data_pSgvgTq",
	"$s18AppIntentsServices23EntityPropertyWrappableMp",
	"$s18AppIntentsServices26IntentValueSequenceElementMp",
	"$s18AppIntentsServices26IntentValueSequenceElementP14canConvertFromySbSo11LNValueTypeCFZTq",
	"$s18AppIntentsServices26IntentValueSequenceElementPAA0dE0Tb",
	"$s18AppIntentsServices27IntentValueTypeIdentifiableMp",
	"$s18AppIntentsServices27IntentValueTypeIdentifiableP02lneF0So07LNValueF0CvgZTq",
	"$s18AppIntentsServices27IntentValueTypeIdentifiablePAA0dE15SequenceElementTb",
	"$s18AppIntentsServices27IntentValueTypeIdentifiablePAAE10canConvertySbSo7LNValueCSgFZ",
	"$s18AppIntentsServices27IntentValueTypeIdentifiablePAAE14canConvertFromySbSo07LNValueF0CFZ",
	"$s18AppIntentsServices28IntentValueOptionalWrappableMp",
	"$s18AppIntentsServices28IntentValueOptionalWrappablePAA0dE0Tb",
]
let handle = dlopen("/System/Library/PrivateFrameworks/AppIntentsServices.framework/Versions/A/AppIntentsServices", RTLD_LAZY | RTLD_NOLOAD)
check(handle != nil, "AppIntentsServices image is loaded")
for sym in expectedSymbols {
	check(handle != nil && dlsym(handle, sym) != nil, "dlsym \(sym)")
}

exit(failures == 0 ? 0 : 1)
