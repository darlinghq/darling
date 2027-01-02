import AppIntents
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

private enum SampleReadingState: String, AppEnum, Sendable {
    case unread
    case finished

    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Reading State" }
    static var caseDisplayRepresentations: [SampleReadingState: DisplayRepresentation] {
        [.unread: "Unread", .finished: "Finished"]
    }
}

private enum SampleSetError: Error, Equatable {
    case rejected
}

private final class StateBox: @unchecked Sendable {
    private let lock = NSLock()
    private var _isFlagged: Bool = false
    private var _readingState: SampleReadingState = .unread
    private var _rejectNextSet: Bool = false

    var isFlagged: Bool {
        lock.lock()
        defer { lock.unlock() }
        return _isFlagged
    }

    var readingState: SampleReadingState {
        lock.lock()
        defer { lock.unlock() }
        return _readingState
    }

    func setFlagged(_ value: Bool) throws {
        lock.lock()
        defer { lock.unlock() }
        if _rejectNextSet { throw SampleSetError.rejected }
        _isFlagged = value
    }

    func setReadingState(_ value: SampleReadingState) {
        lock.lock()
        defer { lock.unlock() }
        _readingState = value
    }

    func setRejectNext(_ value: Bool) {
        lock.lock()
        defer { lock.unlock() }
        _rejectNextSet = value
    }
}

private typealias DeferredFlag = _EntityDeferredPropertyValue<SampleItemEntity, Bool>
private typealias DeferredReadingState = _EntityDeferredPropertyValue<SampleItemEntity, SampleReadingState>

private struct DummyQuery: EntityQuery {
    func entities(for identifiers: [String]) async throws -> [SampleItemEntity] { [] }
}

private struct UpdateFlagIntent: _EntityPropertyUpdatingIntent {
    typealias PropertyReference = _IntentUpdatableEntityProperty<SampleItemEntity, DeferredFlag, UpdateFlagIntent>
    static var title: LocalizedStringResource { "Update Flag" }
    var entity: SampleItemEntity = SampleItemEntity(id: "", box: StateBox())
    var property: Bool = false
    static var binding: KeyPath<SampleItemEntity, PropertyReference> { \SampleItemEntity.$flagged }
    init() {}
    func perform() async throws -> some IntentResult { .result() }
}

private struct UpdateStateIntent: _EntityPropertyUpdatingIntent {
    typealias PropertyReference = _IntentUpdatableEntityProperty<SampleItemEntity, DeferredReadingState, UpdateStateIntent>
    static var title: LocalizedStringResource { "Update State" }
    var entity: SampleItemEntity = SampleItemEntity(id: "", box: StateBox())
    var property: SampleReadingState = .unread
    static var binding: KeyPath<SampleItemEntity, PropertyReference> { \SampleItemEntity.$readingState }
    init() {}
    func perform() async throws -> some IntentResult { .result() }
}

private struct SampleItemEntity: AppEntity {
    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Sample Item" }
    static var defaultQuery = DummyQuery()

    let id: String
    let box: StateBox

    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(id)") }

    @EntityProperty(title: "Deferred Flag", _get: { entity in
        await Task.yield()
        return entity.box.isFlagged
    })
    var readonlyFlag: DeferredFlag

    @_IntentUpdatableEntityProperty<SampleItemEntity, DeferredFlag, UpdateFlagIntent>(
        title: "Flagged",
        get: { entity in
            await Task.yield()
            return entity.box.isFlagged
        },
        set: { entity, newVal in
            await Task.yield()
            try entity.box.setFlagged(newVal)
        },
        intent: UpdateFlagIntent.self
    )
    var flagged: DeferredFlag

    @_IntentUpdatableEntityProperty<SampleItemEntity, DeferredReadingState, UpdateStateIntent>(
        title: "Reading State",
        get: { entity in
            await Task.yield()
            return entity.box.readingState
        },
        set: { entity, newVal in
            await Task.yield()
            entity.box.setReadingState(newVal)
        },
        intent: UpdateStateIntent.self
    )
    var readingState: DeferredReadingState
}

@main
struct AppIntentsUpdatableDialogTest {
    static func main() async {
        // 1. Verify all 32 target symbols in AppIntents.framework
        let handle = dlopen("/System/Library/Frameworks/AppIntents.framework/Versions/A/AppIntents", RTLD_NOW)
        check(handle != nil, "dlopen AppIntents")
        let syms = [
            "$s10AppIntents0A6EntityPAAE9_setValue_3foryqd___s7KeyPathCyxAA016_IntentUpdatableC8PropertyCyxqd_0_qd_1_GGtYaK0C0Qyd_0_Rsz0E0Qyd_0_Rsd__AA09_DeferrediE0Rd_0_s8SendableRd_0_AA01_ck8UpdatingI0Rd_1_0K9Reference_AN0E4TypeQYd_1_ATRtd__AS_ALQYd_1_AMRSr1_lF",
            "$s10AppIntents0A6EntityPAAE9_setValue_3foryqd___s7KeyPathCyxAA016_IntentUpdatableC8PropertyCyxqd_0_qd_1_GGtYaK0C0Qyd_0_Rsz0E0Qyd_0_Rsd__AA09_DeferrediE0Rd_0_s8SendableRd_0_AA01_ck8UpdatingI0Rd_1_0K9Reference_AN0E4TypeQYd_1_ATRtd__AS_ALQYd_1_AMRSr1_lFTu",
            "$s10AppIntents12IntentDialogV010_GeneratedD7ContentV10fromResult7options08fallbackD0AEy_xq_GAC01_E9ContainerVyXE_AA01_eF7OptionsVSgAA01_eF8FallbackVSgtcfC",
            "$s10AppIntents12IntentDialogV010_GeneratedD7ContentVMn",
            "$s10AppIntents12IntentDialogV16_CapturedContentV6entity_AEy_xGx_AC19_GeneratedContainerVyXEtYacAA0A6EntityRzrlufC",
            "$s10AppIntents12IntentDialogV16_CapturedContentV6entity_AEy_xGx_AC19_GeneratedContainerVyXEtYacAA0A6EntityRzrlufCTu",
            "$s10AppIntents12IntentDialogV16_CapturedContentVMn",
            "$s10AppIntents12IntentDialogV4from15capturedContentA2C010_GenerateddG0Vy_xq_G_AC09_CapturedG0Vy_q_GtcAA0aC0RzAA01_C5ValueR_r0_lufC",
            "$s10AppIntents14EntityPropertyCA2A20_DeferredIntentValueRzrlE5title4_getACyxG10Foundation23LocalizedStringResourceV_0G0Qz0C0QzYaKctcfC",
            "$s10AppIntents20_DialogBuilderEntityO10buildBlockyAA06IntentC0V19_GeneratedContainerVqd__AA18_NLGRepresentationRd__lFZ",
            "$s10AppIntents20_DialogBuilderEntityO15buildExpressionyAA018_NLGRepresentationE0VyxGs7KeyPathCyxAA016_IntentUpdatableE8PropertyCyxqd_0_qd__GGAA0aE0RzAA01_em8UpdatingK0Rd__AA01_K5ValueRd_0_s8SendableRd_0_r0_lFZ",
            "$s10AppIntents24_GeneratedContentOptionsVMa",
            "$s10AppIntents24_GeneratedContentOptionsVMn",
            "$s10AppIntents24_NLGRepresentationEntityVMn",
            "$s10AppIntents24_NLGRepresentationEntityVyxGAA01_C0AAMc",
            "$s10AppIntents25_GeneratedContentFallbackVMa",
            "$s10AppIntents25_GeneratedContentFallbackVMn",
            "$s10AppIntents29_EntityPropertyUpdatingIntentMp",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP0D9ReferenceAC_AA01_f9UpdatablecD13RepresentableTn",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP6entity0D9Reference_0C0QZvMTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP6entity0D9Reference_0C0QZvgTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP6entity0D9Reference_0C0QZvsTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP7bindings7KeyPathCy0D9Reference_0C0QZAGQzGvgZTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP8property0D9Reference_5Value0I4TypeQZvMTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP8property0D9Reference_5Value0I4TypeQZvgTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentP8property0D9Reference_5Value0I4TypeQZvsTq",
            "$s10AppIntents29_EntityPropertyUpdatingIntentPAA0aF0Tb",
            "$s10AppIntents30_IntentUpdatableEntityPropertyCA2A09_DeferredC5ValueR_AA0A4Enum0H4TypeRp_rlE5title3get3set6intentACyxq_q0_G10Foundation23LocalizedStringResourceV_0H0Qy_0E0Qy_YaKcyAS_AQtYaKcq0_mtcfC",
            "$s10AppIntents30_IntentUpdatableEntityPropertyCA2A09_DeferredC5ValueR_Sb0H4TypeRt_rlE5title3get3set6intentACyxq_q0_G10Foundation23LocalizedStringResourceV_0H0Qy_0E0Qy_YaKcyAR_APtYaKcq0_mtcfC",
            "$s10AppIntents30_IntentUpdatableEntityPropertyCMn",
            "$s10AppIntents30_IntentUpdatableEntityPropertyCyxq_q0_GAA01_cdeF13RepresentableAAMc",
            "$s17PropertyReference10AppIntents07_EntityA14UpdatingIntentPTl",
        ]
        for sym in syms {
            check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
        }

        // 2. Test EntityProperty(title:_get:) + _IntentUpdatableEntityProperty + AppEntity._setValue(_:for:)
        let box = StateBox()
        let item = SampleItemEntity(id: "item-1", box: box)
        check(item.$readonlyFlag.title.key == "Deferred Flag", "EntityProperty(title:_get:) preserves title")
        check(item.$flagged.title.key == "Flagged", "_IntentUpdatableEntityProperty Bool preserves title")
        check(item.$flagged.intentType == UpdateFlagIntent.self && !item.$flagged.isOptional,
              "_IntentUpdatableEntityProperty Bool exposes intentType and isOptional")
        check(UpdateFlagIntent.binding == \SampleItemEntity.$flagged,
              "UpdateFlagIntent.binding matches key path")
        check(item.$readingState.title.key == "Reading State", "_IntentUpdatableEntityProperty AppEnum preserves title")
        check(item.$readingState.intentType == UpdateStateIntent.self && !item.$readingState.isOptional,
              "_IntentUpdatableEntityProperty AppEnum exposes intentType and isOptional")
        check(UpdateStateIntent.binding == \SampleItemEntity.$readingState,
              "UpdateStateIntent.binding matches key path")

        // Reading a property without a value stops the program.
        check(item.readonlyFlag === item.readonlyFlag, "EntityProperty(title:_get:) has a deferred value")
        check(item.flagged === item.flagged, "_IntentUpdatableEntityProperty Bool has a deferred value")
        check(item.readingState === item.readingState, "_IntentUpdatableEntityProperty AppEnum has a deferred value")

        do {
            try await item._setValue(true, for: \SampleItemEntity.$flagged)
            check(box.isFlagged == true, "AppEntity._setValue updates Bool updatable property via setter")
        } catch {
            check(false, "AppEntity._setValue Bool threw unexpectedly: \(error)")
        }

        do {
            try await item._setValue(SampleReadingState.finished, for: \SampleItemEntity.$readingState)
            check(box.readingState == .finished, "AppEntity._setValue updates AppEnum updatable property via setter")
        } catch {
            check(false, "AppEntity._setValue AppEnum threw unexpectedly: \(error)")
        }

        // Verify setter error propagation
        box.setRejectNext(true)
        var caughtExpected = false
        do {
            try await item._setValue(false, for: \SampleItemEntity.$flagged)
        } catch let err as SampleSetError where err == .rejected {
            caughtExpected = true
        } catch {
            caughtExpected = false
        }
        check(caughtExpected && box.isFlagged == true,
              "AppEntity._setValue propagates thrown error without mutating state")

        // 3. Test _DialogBuilderEntity + IntentDialog._GeneratedDialogContent + _CapturedContent + init(from:capturedContent:)
        func dialogFullKey(_ dialog: IntentDialog) -> String? {
            for child in Mirror(reflecting: dialog).children {
                if child.label == "full", let res = child.value as? LocalizedStringResource {
                    return res.key
                }
            }
            return nil
        }

        let rep = _DialogBuilderEntity<SampleItemEntity>.buildExpression(\SampleItemEntity.$flagged)
        check(!rep.description.isEmpty, "_DialogBuilderEntity.buildExpression produces non-empty _NLGRepresentationEntity")
        let container = _DialogBuilderEntity<SampleItemEntity>.buildBlock(rep)
        var fromResultCalls = 0
        let fallback = _GeneratedContentFallback(IntentDialog("Fallback text"))
        let generated = IntentDialog._GeneratedDialogContent<UpdateFlagIntent, SampleItemEntity>(
            fromResult: {
                fromResultCalls += 1
                return container
            },
            options: _GeneratedContentOptions(),
            fallbackDialog: fallback
        )
        check(fromResultCalls == 1, "_GeneratedDialogContent.init invokes fromResult closure")

        var capturedCalls = 0
        let captured = await IntentDialog._CapturedContent<SampleItemEntity>(entity: item) {
            capturedCalls += 1
            return _DialogBuilderEntity<SampleItemEntity>.buildBlock(
                _DialogBuilderEntity<SampleItemEntity>.buildExpression(\SampleItemEntity.$readingState)
            )
        }
        check(capturedCalls == 1, "_CapturedContent.init invokes content closure")

        let dialogWithFallback = IntentDialog(from: generated, capturedContent: captured)
        check(dialogFullKey(dialogWithFallback) == "Fallback text",
              "IntentDialog(from:capturedContent:) uses fallbackDialog when provided")

        let generatedEmpty = IntentDialog._GeneratedDialogContent<UpdateFlagIntent, SampleItemEntity>(
            fromResult: { _DialogBuilderEntity<SampleItemEntity>.buildBlock(rep) },
            options: nil,
            fallbackDialog: nil
        )
        let dialogDefault = IntentDialog(from: generatedEmpty, capturedContent: captured)
        check(dialogFullKey(dialogDefault) == "",
              "IntentDialog(from:capturedContent:) defaults cleanly when fallbackDialog is nil")

        if let h = handle { dlclose(h) }
        print("appintents_updatable_dialog: \(passed) passed, \(failed) failed")
        if failed == 0 {
            print("PASS all")
        }
        exit(failed == 0 ? 0 : 1)
    }
}
