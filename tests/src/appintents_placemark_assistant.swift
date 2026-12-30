import AppIntents
@preconcurrency import CoreLocation
import Darwin
import Foundation

private var passed = 0
private var failed = 0

private func check(_ cond: Bool, _ msg: String) {
    if cond {
        passed += 1
        print("PASS \(msg)")
    } else {
        failed += 1
        fputs("FAIL: \(msg)\n", stderr)
    }
}

private func checkExport(_ handle: UnsafeMutableRawPointer?, _ sym: String) {
    check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
}

private var summaryCaseRuns = 0

@available(macOS 15.0, iOS 18.0, *)
enum SampleMode: String, AppEnum, CaseIterable {
    case alpha
    case beta
    case gamma

    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Mode" }
    static var caseDisplayRepresentations: [SampleMode: DisplayRepresentation] {
        [.alpha: "Alpha", .beta: "Beta", .gamma: "Gamma"]
    }
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleSummaryAndAssistantIntent: AppIntent, _AllowedTargetsProvidingV1 {
    static var title: LocalizedStringResource { "Sample Action" }
    static var _allowedTargets: [_IntentTarget] { [.main] }

    @Parameter(title: "Mode")
    var mode: SampleMode

    @Parameter(title: "Label")
    var label: String

    static var parameterSummary: some ParameterSummary {
        Switch(\.$mode) {
            Case(.alpha) {
                recordCase()
            }
            Case(.beta) {
                recordCase()
            }
            Case(.gamma) {
                recordCase()
            }
            DefaultCase {
                recordCase()
            }
        }
    }

    @inline(never)
    private static func recordCase() -> Summary {
        summaryCaseRuns += 1
        return Summary("Case \(\.$label)")
    }

    func perform() async throws -> some IntentResult { .result() }
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleLocationEntity: AppEntity {
    struct Query: EntityQuery {
        init() {}
        func entities(for identifiers: [String]) async throws -> [SampleLocationEntity] { [] }
    }

    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Location" }
    static var defaultQuery: Query { Query() }

    let id: String
    var displayRepresentation: DisplayRepresentation { "Location" }

    @Property(title: "Primary Place")
    var primaryPlace: CLPlacemark?

    @Property()
    var secondaryPlace: CLPlacemark?

    @Property(title: "Required Place")
    var requiredPlace: CLPlacemark

    init(id: String) {
        self.id = id
    }
}

@inline(never)
private func resolverCount<T: _IntentValue>(_: T.Type) -> Int {
    Array(T.defaultResolverSpecification).count
}

@available(macOS 15.0, iOS 18.0, *)
@inline(never)
private func allowedTargetsViaProtocol<T: _AllowedTargetsProvidingV1>(_: T.Type) -> [_IntentTarget] {
    T._allowedTargets
}

@main
struct AppIntentsPlacemarkAssistantTest {
    static func main() {
        let handle = dlopen("/System/Library/Frameworks/AppIntents.framework/Versions/A/AppIntents", RTLD_NOW)
        check(handle != nil, "dlopen AppIntents")

        let expectedExports: [String] = [
            // CLPlacemark: _IntentValue + EntityProperty<CLPlacemark> (3)
            "$sSo11CLPlacemarkC10AppIntents12_IntentValueACMc",
            "$s10AppIntents14EntityPropertyCAASo11CLPlacemarkC9ValueTypeRtzrlE5titleACyxG10Foundation23LocalizedStringResourceV_tcfC",
            "$s10AppIntents14EntityPropertyCAASo11CLPlacemarkC9ValueTypeRtzrlEACyxGycfC",
            // ParameterSummaryCaseBuilder 3-case + default (1)
            "$s10AppIntents27ParameterSummaryCaseBuilderO10buildBlockyAA0cd5TupleE9ConditionVyxq_qd___qd_0_qd_1_AA0cd7DefaulteJ0Vyxq_qd_2_GtGqd___qd_0_qd_1_AIt6IntentQyd__RszAA01_cd6SwitchE0Rd__AaMRd_0_AaMRd_1_AA0cD0Rd_2_AKQyd_0_ALRSAKQyd_1_AORSr2_lFZ",
            // _AssistantIntent overloads + preserved PartialKeyPath subscript (5)
            "$s10AppIntents16_AssistantIntentV0D10ProjectionC13dynamicMembers7KeyPathCyxqd__GAI_tcAA01_D5ValueRd__luig",
            "$s10AppIntents16_AssistantIntentV0D10ProjectionC13dynamicMembers14PartialKeyPathCyxGs0iJ0Cyxqd__G_tcAA01_D5ValueRd__luig",
            "$s10AppIntents16_AssistantIntentV5ValueV_3forAEq__s7KeyPathCyxq_GtcAA0aD0RzAA0A4EnumR_r0_lufC",
            "$s10AppIntents16_AssistantIntentV_7phrases15parameterValues8implyingACx_SayAC6PhraseVy_xGGAC0D10ProjectionCy_xGXESayAC5ValueVGAMXEApMXEtcAA0aD0RzlufC",
            "$s10AppIntents16_AssistantIntentV_7phrases8implyingACx_SayAC6PhraseVy_xGGAC0D10ProjectionCy_xGXESayAC5ValueVGALXEtcAA0aD0RzlufC",
            // _IntentTarget + _AllowedTargetsProvidingV1 (5)
            "$s10AppIntents13_IntentTargetV4mainACvgZ",
            "$s10AppIntents13_IntentTargetVMa",
            "$s10AppIntents13_IntentTargetVMn",
            "$s10AppIntents26_AllowedTargetsProvidingV1Mp",
            "$s10AppIntents26_AllowedTargetsProvidingV1P08_allowedD0SayAA13_IntentTargetVGvgZTq",
        ]
        for sym in expectedExports {
            checkExport(handle, sym)
        }

        // CLPlacemark: _IntentValue & EntityProperty (optional and non-optional, wrappedValue read/write)
        check(resolverCount(CLPlacemark.self) == 0, "CLPlacemark: _IntentValue defaultResolverSpecification empty")
        let locEntity = SampleLocationEntity(id: "loc-1")
        check(String(localized: locEntity.$primaryPlace.title) == "Primary Place", "EntityProperty<CLPlacemark?>(title:)")
        check(locEntity.$primaryPlace.isOptional, "EntityProperty<CLPlacemark?> isOptional")
        check(String(localized: locEntity.$secondaryPlace.title) == "", "EntityProperty<CLPlacemark?>() empty title")
        check(!locEntity.$requiredPlace.isOptional, "EntityProperty<CLPlacemark> isOptional is false")
        check(String(localized: locEntity.$requiredPlace.title) == "Required Place", "EntityProperty<CLPlacemark>(title:)")
        let placemark = CLPlacemark()
        locEntity.primaryPlace = placemark
        locEntity.requiredPlace = placemark
        check(locEntity.primaryPlace === placemark && locEntity.requiredPlace === placemark,
              "EntityProperty<CLPlacemark> wrappedValue get/set round-trip")

        // ParameterSummaryCaseBuilder 3-case + default actually invokes all 4 case closures
        summaryCaseRuns = 0
        _ = SampleSummaryAndAssistantIntent.parameterSummary
        check(summaryCaseRuns == 4, "ParameterSummaryCaseBuilder 3-case + default evaluated all 4 closures")

        // _AssistantIntent overloads invoke closures and project exact KeyPaths
        let intent = SampleSummaryAndAssistantIntent()
        var phrasesRan1 = false
        var paramsRan1 = false
        var implyRan1 = false
        var labelKPMatches = false
        var modeKPMatches = false
        _ = _AssistantIntent(
            intent,
            phrases: { proj in
                let kp: KeyPath<SampleSummaryAndAssistantIntent, String> = proj.label
                let _ = { phrasesRan1 = true; labelKPMatches = (kp == \SampleSummaryAndAssistantIntent.label) }()
                "Run \(kp) in \(.applicationName)"
            },
            parameterValues: { proj in
                let _ = { paramsRan1 = true }()
                _AssistantIntent.Value(for: proj.label) { "Example" }
            },
            implying: { proj in
                let modeKP: KeyPath<SampleSummaryAndAssistantIntent, SampleMode> = proj.mode
                let _ = { implyRan1 = true; modeKPMatches = (modeKP == \SampleSummaryAndAssistantIntent.mode) }()
                _AssistantIntent.Value(.alpha, for: modeKP)
            }
        )
        check(phrasesRan1 && paramsRan1 && implyRan1 && labelKPMatches && modeKPMatches,
              "_AssistantIntent(phrases:parameterValues:implying:) invoked closures with exact KeyPaths")

        var phrasesRan2 = false
        var implyRan2 = false
        _ = _AssistantIntent(
            intent,
            phrases: { _ in
                let _ = { phrasesRan2 = true }()
                "Run default in \(.applicationName)"
            },
            implying: { proj in
                let _ = { implyRan2 = true }()
                _AssistantIntent.Value(.beta, for: proj.mode)
            }
        )
        check(phrasesRan2 && implyRan2, "_AssistantIntent(phrases:implying:) invoked closures")

        // _IntentTarget (Hashable + Equatable) & _AllowedTargetsProvidingV1 via protocol witness dispatch
        let targets = allowedTargetsViaProtocol(SampleSummaryAndAssistantIntent.self)
        check(targets.count == 1 && targets[0] == _IntentTarget.main,
              "_AllowedTargetsProvidingV1 protocol dispatch returns [.main]")
        let targetSet: Set<_IntentTarget> = [_IntentTarget.main]
        check(targetSet.contains(.main), "_IntentTarget Hashable works in Set")

        print("appintents_placemark_assistant: \(passed) passed, \(failed) failed")
        if failed == 0 {
            print("PASS all")
        }
        exit(failed == 0 ? 0 : 1)
    }
}
