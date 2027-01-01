// Copyright (C) 2026 Darling Developers
//
// Tests AppIntents ResolverSpecificationBuilder, _IntentValueRepresentable,
// and IntentParameter initializers (AppEnum optionsProvider, IntentFile supportedTypeIdentifiers,
// AppEntity resolvers, URL untitled, Date titled, _SystemIntentValue, _IntentValueRepresentable,
// and Measurement<UnitDuration>).

import AppIntents
import Darwin
import Foundation

private struct SampleEntityQuery: EntityQuery {
    func entities(for identifiers: [String]) async throws -> [SampleEntity] { [] }
}

private struct SampleEntity: AppEntity {
    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Sample" }
    static var defaultQuery: SampleEntityQuery { SampleEntityQuery() }

    let id: String
    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(id)") }
}

private struct StringToSampleResolver: Resolver {
    let tag: String
    func resolve(from input: String, context: IntentParameterContext<SampleEntity>) async throws -> SampleEntity? {
        SampleEntity(id: "\(tag):\(input)")
    }
}

private struct IntToSampleResolver: Resolver {
    let offset: Int
    func resolve(from input: Int, context: IntentParameterContext<SampleEntity>) async throws -> SampleEntity? {
        SampleEntity(id: "\(input + offset)")
    }
}

private struct BoolToSampleResolver: Resolver {
    let flag: Bool
    func resolve(from input: Bool, context: IntentParameterContext<SampleEntity>) async throws -> SampleEntity? {
        SampleEntity(id: "\(input == flag)")
    }
}

private enum SampleChoice: String, AppEnum {
    case alpha
    case beta

    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Choice" }
    static var caseDisplayRepresentations: [SampleChoice: DisplayRepresentation] {
        [.alpha: "Alpha", .beta: "Beta"]
    }
}

private struct SampleChoiceProvider: DynamicOptionsProvider {
    func results() async throws -> [SampleChoice] { [.alpha, .beta] }
}

private struct SampleSystemValue: _SystemIntentValue {
    let label: String
    static var typeDisplayRepresentation: TypeDisplayRepresentation { "System" }
    static var defaultResolverSpecification: EmptyResolverSpecification<SampleSystemValue> { EmptyResolverSpecification() }
    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(label)") }
}

private enum SampleUnionValue: _IntentValueRepresentable, Sendable {
    case text(String)
    case number(Int)

    static var defaultResolverSpecification: EmptyResolverSpecification<SampleUnionValue> { EmptyResolverSpecification() }
    static var allIntentValueTypes: [any _IntentValue.Type] { [String.self, Int.self] }
    var asIntentValue: any _IntentValue {
        switch self {
        case .text(let s): return s
        case .number(let n): return n
        }
    }
}

@ResolverSpecificationBuilder<SampleEntity>
private func buildSingleResolver() -> some ResolverSpecification {
    StringToSampleResolver(tag: "one")
}

@ResolverSpecificationBuilder<SampleEntity>
private func buildTripleResolvers(tag: String, offset: Int, flag: Bool) -> some ResolverSpecification {
    StringToSampleResolver(tag: tag)
    IntToSampleResolver(offset: offset)
    BoolToSampleResolver(flag: flag)
}

@main
struct AppIntentsResolversParamsTest {
    static func main() async {
        setbuf(stdout, nil)
        var failures = 0
        func check(_ condition: Bool, _ what: String) {
            print(condition ? "PASS" : "FAIL", what)
            if !condition { failures += 1 }
        }

        let symbols = [
            "$s10AppIntents28ResolverSpecificationBuilderO0D0VMn",
            "$s10AppIntents28ResolverSpecificationBuilderO0D0Vyx_qd__qd_0_qd_0_Qp_QPGAA0cD0AAMc",
            "$s10AppIntents28ResolverSpecificationBuilderO15buildExpressionyqd__qd__6OutputQyd__RszAA0C0Rd__lFZ",
            "$s10AppIntents28ResolverSpecificationBuilderO17buildPartialBlock11accumulated4nextAC0D0Vyx_xqd__qd__Qp_qd_0_QPGAHyx_xqd__qd__Qp_QPG_qd_0_tRvd__AA0C0Rd__AaKRd_0_r0_lFZ",
            "$s10AppIntents28ResolverSpecificationBuilderO17buildPartialBlock5firstAC0D0Vyx_xqd___QPGqd___tAA0C0Rd__lFZ",
            "$s10AppIntents25_IntentValueRepresentableMp",
            "$s10AppIntents25_IntentValueRepresentablePAA01_cD0Tb",
            "$s10AppIntents25_IntentValueRepresentableP03allcD5TypesSayAA01_cD0_pXpGvgZTq",
            "$s10AppIntents25_IntentValueRepresentableP02ascD0AA01_cD0_pvgTq",
            "$s10Foundation11MeasurementVyxG10AppIntents12_IntentValueAEMc",
            "$s10AppIntents15IntentParameterCA2A0A4Enum9ValueTypeRpzrlE5title11description7default07requestF6Dialog0k14DisambiguationL023inputConnectionBehavior15supportedValues15optionsProviderACyxG10Foundation23LocalizedStringResourceV_ARSg09UnwrappedG0QzSgYtAA0cL0VSgAyA05InputoP0OYtSayAFGqd__tcAA014DynamicOptionsT0Rd__07DefaultF0_AEQYd__AFRSlufC",
            "$s10AppIntents15IntentParameterCA2A0C4FileV9ValueTypeRtzrlE5title11description7default09supportedG11Identifiers07requestF6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_AQSg09UnwrappedG0QzSgYtSaySSGYtAA0cN0VSgAA05InputpQ0OYttcfC",
            "$s10AppIntents15IntentParameterCA2A0A6Entity9ValueTypeRpzrlE5title11description7default07requestF6Dialog0k14DisambiguationL023inputConnectionBehavior9resolversACyxG10Foundation23LocalizedStringResourceV_AQSg09UnwrappedG0QzSgAA0cL0VSgAxA05InputoP0OYtqd__yctcAA21ResolverSpecificationRd__lufC",
            "$s10AppIntents15IntentParameterCAA10Foundation3URLV9ValueTypeRtzrlE11description7default07requestG6Dialog23inputConnectionBehaviorACyxGAD23LocalizedStringResourceVSg_09UnwrappedH0QzSgAA0cL0VSgAA05InputnO0OYttcfC",
            "$s10AppIntents15IntentParameterCAA10Foundation4DateV9ValueTypeRtzrlE5title11description4kind07requestG6Dialog23inputConnectionBehaviorACyxGAD23LocalizedStringResourceV_APSgAC0F4KindOyx_GYtAA0cM0VSgAA05InputoP0OYttcfC",
            "$s10AppIntents15IntentParameterCA2A07_SystemC5Value0F4TypeRpzrlE11description7default07requestF6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceVSg_09UnwrappedG0QzSgAA0cK0VSgAA05InputmN0OYttcfC",
            "$s10AppIntents15IntentParameterCA2A01_C18ValueRepresentable0E4TypeRpzrlE11description07requestE6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceVSg_AA0cJ0VSgAA05InputlM0OYttcfC",
            "$s10AppIntents15IntentParameterCAA10Foundation11MeasurementVySo14NSUnitDurationCG9ValueTypeRtzrlE0H0O7minutesyAMyx_GAOmAA01_cI0Rzs8SendableRzAiKRSlFWC",
            "$s10AppIntents15IntentParameterCAA10Foundation11MeasurementVySo14NSUnitDurationCG9ValueTypeRtzrlE0H0OMn",
            "$s10AppIntents15IntentParameterCAA10Foundation11MeasurementVySo14NSUnitDurationCG9ValueTypeRtzrlE5title11description07defaultI00M4Unit0mN15AdjustForLocale23supportsNegativeNumbers07requestI6Dialog23inputConnectionBehaviorACyxGAD23LocalizedStringResourceV_AVSgSdSgYtAcaiKRSrlE0H0Oyx_GSgYtSbYtSbYtAA0cV0VSgAA05InputxY0OYttcfC",
        ]
        for sym in symbols {
            check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
        }

        // 1. ResolverSpecificationBuilder single + 3-resolver chaining, Sequence iteration, Equatable/Hashable
        let single = buildSingleResolver()
        let singleItems = Array(single)
        check(singleItems.count == 1 && (singleItems.first as? StringToSampleResolver)?.tag == "one",
              "ResolverSpecificationBuilder single resolver iteration")

        let tripleA = buildTripleResolvers(tag: "a", offset: 10, flag: true)
        let tripleA2 = buildTripleResolvers(tag: "a", offset: 10, flag: true)
        let tripleB = buildTripleResolvers(tag: "a", offset: 10, flag: false)
        let tripleItems = Array(tripleA)
        check(tripleItems.count == 3
              && (tripleItems[0] as? StringToSampleResolver)?.tag == "a"
              && (tripleItems[1] as? IntToSampleResolver)?.offset == 10
              && (tripleItems[2] as? BoolToSampleResolver)?.flag == true,
              "ResolverSpecificationBuilder 3-resolver chain preserves order and values")
        check(tripleA == tripleA2 && tripleA.hashValue == tripleA2.hashValue && tripleA != tripleB,
              "ResolverSpecificationBuilder.Specification Equatable and Hashable")

        // 2. AppEntity IntentParameter with resolvers builder (must not invoke closure eagerly)
        var resolversInvoked = false
        let entityParam = IntentParameter<SampleEntity?>(
            title: "Entity",
            default: SampleEntity(id: "init"),
            resolvers: {
                StringToSampleResolver(tag: { resolversInvoked = true; return "s" }())
                IntToSampleResolver(offset: 5)
            }
        )
        check(!resolversInvoked && entityParam.defaultValue?.id == "init" && entityParam.wrappedValue?.id == "init",
              "IntentParameter<AppEntity> with resolvers keeps default without eager invocation")

        // 3. AppEnum IntentParameter with optionsProvider
        let enumParam = IntentParameter<SampleChoice>(
            title: "Choice",
            default: .beta,
            supportedValues: [.alpha, .beta],
            optionsProvider: SampleChoiceProvider()
        )
        check(enumParam.defaultValue == .beta && enumParam.wrappedValue == .beta,
              "IntentParameter<AppEnum> with optionsProvider keeps default")

        // 4. IntentFile IntentParameter with supportedTypeIdentifiers
        let fileParam = IntentParameter<IntentFile?>(
            title: "Document",
            supportedTypeIdentifiers: ["public.data", "public.text"]
        )
        check(fileParam.isOptional && fileParam.wrappedValue == nil,
              "IntentParameter<IntentFile> with supportedTypeIdentifiers constructs")

        // 5. URL untitled and Date titled
        let sampleURL = URL(string: "https://example.com")!
        let urlParam = IntentParameter<URL>(description: "Target URL", default: sampleURL)
        check(urlParam.defaultValue == sampleURL && urlParam.wrappedValue == sampleURL,
              "IntentParameter<URL> untitled keeps default")

        let dateParam = IntentParameter<Date?>(title: "When", kind: .date)
        check(dateParam.isOptional && dateParam.wrappedValue == nil,
              "IntentParameter<Date> titled with kind constructs")

        // 6. _SystemIntentValue untitled and _IntentValueRepresentable untitled
        let sysParam = IntentParameter<SampleSystemValue>(
            description: "System Value",
            default: SampleSystemValue(label: "sys")
        )
        check(sysParam.defaultValue?.label == "sys" && sysParam.wrappedValue.label == "sys",
              "IntentParameter<_SystemIntentValue> untitled keeps default")

        let repParam = IntentParameter<SampleUnionValue?>(description: "Union")
        check(SampleUnionValue.allIntentValueTypes.count == 2
              && (SampleUnionValue.text("hi").asIntentValue as? String) == "hi"
              && repParam.isOptional && repParam.wrappedValue == nil,
              "_IntentValueRepresentable protocol and IntentParameter untitled")

        // 7. Measurement<UnitDuration> Duration enum (all 7 cases), fallback unit, nil default, array value
        check(IntentParameter<Measurement<UnitDuration>>.Duration.allCases.count == 7,
              "IntentParameter.Duration has 7 cases")
        let unitChecks: [(IntentParameter<Measurement<UnitDuration>>, UnitDuration)] = [
            (IntentParameter<Measurement<UnitDuration>>(title: "H", defaultValue: 5.0, defaultUnit: .hours), .hours),
            (IntentParameter<Measurement<UnitDuration>>(title: "M", defaultValue: 5.0, defaultUnit: .minutes), .minutes),
            (IntentParameter<Measurement<UnitDuration>>(title: "S", defaultValue: 5.0, defaultUnit: .seconds), .seconds),
            (IntentParameter<Measurement<UnitDuration>>(title: "MS", defaultValue: 5.0, defaultUnit: .milliseconds), .milliseconds),
            (IntentParameter<Measurement<UnitDuration>>(title: "US", defaultValue: 5.0, defaultUnit: .microseconds), .microseconds),
            (IntentParameter<Measurement<UnitDuration>>(title: "NS", defaultValue: 5.0, defaultUnit: .nanoseconds), .nanoseconds),
            (IntentParameter<Measurement<UnitDuration>>(title: "PS", defaultValue: 5.0, defaultUnit: .picoseconds), .picoseconds),
        ]
        check(unitChecks.allSatisfy { $0.0.defaultValue == Measurement(value: 5.0, unit: $0.1) },
              "IntentParameter.Duration maps all 7 cases to matching UnitDuration")

        let defaultUnitFallback = IntentParameter<Measurement<UnitDuration>>(title: "Fallback", defaultValue: 30.0)
        check(defaultUnitFallback.defaultValue == Measurement(value: 30.0, unit: UnitDuration.seconds),
              "IntentParameter<Measurement<UnitDuration>> nil defaultUnit falls back to seconds")

        let nilDuration = IntentParameter<Measurement<UnitDuration>?>(title: "Optional")
        check(nilDuration.defaultValue == nil && nilDuration.wrappedValue == nil,
              "IntentParameter<Measurement<UnitDuration>?> nil default stays nil")

        let arrayDuration = IntentParameter<[Measurement<UnitDuration>]?>(title: "Array", defaultValue: 10.0, defaultUnit: .minutes)
        check(arrayDuration.defaultValue == nil && arrayDuration.wrappedValue == nil,
              "IntentParameter<[Measurement<UnitDuration>]?> safely ignores scalar default")

        print(failures == 0 ? "PASS all" : "FAIL \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
