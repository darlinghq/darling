// Copyright (C) 2026 Darling Developers
//
// Tests AppIntents AppIntentsPackage, TransientAppEntity/_TransientAppEntityQuery,
// DeprecatedAppIntent/IntentDeprecation, and AppIntentError.Kind / custom initializers /
// _PrebuiltAppIntentError / _UnrecoverableError.

import AppIntents
import Darwin
import Foundation

private struct LeafPackage: AppIntentsPackage {}

private struct RootPackage: AppIntentsPackage {
    static var includedPackages: [any AppIntentsPackage.Type] { [LeafPackage.self] }
}

private struct EphemeralEntity: TransientAppEntity {
    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Ephemeral" }
    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "Ephemeral") }
    init() {}
}

private struct ReplacementAction: AppIntent {
    static var title: LocalizedStringResource { "Replacement" }
    func perform() async throws -> some IntentResult { .result() }
}

private struct LegacyReplacedIntent: DeprecatedAppIntent {
    static var title: LocalizedStringResource { "Legacy Replaced" }
    static var deprecation: IntentDeprecation<ReplacementAction> {
        IntentDeprecation(replacedBy: ReplacementAction.self)
    }
    func perform() async throws -> some IntentResult { .result() }
}

private struct LegacyDefaultIntent: DeprecatedAppIntent {
    static var title: LocalizedStringResource { "Legacy Default" }
    func perform() async throws -> some IntentResult { .result() }
}

private struct SampleUnderlyingError: CustomNSError {
    static var errorDomain: String { "org.darlinghq.test" }
    var errorCode: Int { 42 }
    var errorUserInfo: [String: Any] { [:] }
}

@main
struct AppIntentsLifecycleErrorsTest {
    static func main() async {
        setbuf(stdout, nil)
        var failures = 0
        func check(_ condition: Bool, _ what: String) {
            print(condition ? "PASS" : "FAIL", what)
            if !condition { failures += 1 }
        }

        let symbols = [
            "$s10AppIntents0aB7PackageMp",
            "$s10AppIntents0aB7PackageP16includedPackagesSayAaB_pXpGvgZTq",
            "$s10AppIntents0aB7PackagePAAE16includedPackagesSayAaB_pXpGvgZ",
            "$s10AppIntents09TransientA6EntityMp",
            "$s10AppIntents09TransientA6EntityPAA0aD0Tb",
            "$s10AppIntents09TransientA6EntityPxycfCTq",
            "$s10AppIntents09TransientA6EntityPAAE12defaultQueryAA01_cadF0VyxGvgZ",
            "$s10AppIntents09TransientA6EntityPAAE2id10Foundation4UUIDVvg",
            "$s10AppIntents010_TransientA11EntityQueryVMn",
            "$s10AppIntents010_TransientA11EntityQueryVyxGAA0dE0AAMc",
            "$s10AppIntents010DeprecatedA6IntentMp",
            "$s10AppIntents010DeprecatedA6IntentPAA0aD0Tb",
            "$s10AppIntents010DeprecatedA6IntentP011ReplacementD0AC_AA0aD0Tn",
            "$s17ReplacementIntent10AppIntents010DeprecatedcB0PTl",
            "$s10AppIntents010DeprecatedA6IntentP11deprecationAA0D11DeprecationVy011ReplacementD0QzGvgZTq",
            "$s10AppIntents010DeprecatedA6IntentPAAE11deprecationAA0D11DeprecationVys5NeverOGvgZ",
            "$s10AppIntents17IntentDeprecationVMn",
            "$s10AppIntents17IntentDeprecationV10replacedByACyxGxm_tcfC",
            "$s10AppIntents0A11IntentErrorV4KindVMa",
            "$s10AppIntents0A11IntentErrorV4KindV7defaultAEvgZ",
            "$s10AppIntents0A11IntentErrorV4KindV9retryableAEvgZ",
            "$s10AppIntents0A11IntentErrorV4KindV11unsupportedAEvgZ",
            "$s10AppIntents0A11IntentErrorV4KindV20interventionRequiredAEvgZ",
            "$s10AppIntents0A11IntentErrorV010predefinedD011descriptionA2C_10Foundation23LocalizedStringResourceVtcfC",
            "$s10AppIntents0A11IntentErrorV11description4kindAC10Foundation23LocalizedStringResourceV_AC4KindVtcfC",
            "$s10AppIntents0A11IntentErrorV11description010underlyingD04kindAC10Foundation23LocalizedStringResourceV_xAC4KindVtcAG13CustomNSErrorRzlufC",
            "$s10AppIntents09_PrebuiltA11IntentErrorVMa",
            "$s10AppIntents09_PrebuiltA11IntentErrorVs0E0AAMc",
            "$s10AppIntents19_UnrecoverableErrorV07unknownD0AA09_Prebuilta6IntentD0VvgZ",
            "$s10AppIntents19_UnrecoverableErrorV14entityNotFoundAA09_Prebuilta6IntentD0VvgZ",
            "$s10AppIntents19_UnrecoverableErrorV16actionNotAllowedAA09_Prebuilta6IntentD0VvgZ",
        ]
        for sym in symbols {
            check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
        }

        // 1. AppIntentsPackage default and custom includedPackages
        check(LeafPackage.includedPackages.isEmpty, "AppIntentsPackage default includedPackages is empty")
        check(RootPackage.includedPackages.count == 1 && RootPackage.includedPackages[0] == LeafPackage.self,
              "AppIntentsPackage custom includedPackages preserves entries")

        // 2. TransientAppEntity + _TransientAppEntityQuery
        let entity = EphemeralEntity()
        let id1 = entity.id
        let id2 = entity.id
        check(id1 != id2 && EphemeralEntity().id != id1, "TransientAppEntity default id is new on every read")
        do {
            let found = try await EphemeralEntity.defaultQuery.entities(for: [id1])
            check(found.isEmpty, "_TransientAppEntityQuery returns empty array")
        } catch {
            check(false, "_TransientAppEntityQuery threw unexpectedly: \(error)")
        }

        // 3. DeprecatedAppIntent + IntentDeprecation
        check(LegacyReplacedIntent.deprecation.replacedBy == ReplacementAction.self,
              "IntentDeprecation(replacedBy:) stores replacement type")
        check(LegacyDefaultIntent.deprecation.replacedBy == nil,
              "DeprecatedAppIntent default deprecation has nil replacedBy")

        // 4. AppIntentError.Kind and custom initializers
        let kinds: Set<AppIntentError.Kind> = [.default, .retryable, .unsupported, .interventionRequired]
        check(kinds.count == 4, "AppIntentError.Kind has 4 distinct values")

        let pred = AppIntentError(predefinedError: .Unrecoverable.entityNotFound, description: "Missing track")
        check(pred == .Unrecoverable.entityNotFound && pred != .Unrecoverable.unknown
              && pred.localizedStringResource.key == "Missing track" && pred.description == "Missing track",
              "AppIntentError(predefinedError:description:) preserves category and custom description")

        let errDefaultOmitted = AppIntentError(description: "General failure")
        let errDefaultExplicit = AppIntentError(description: "General failure", kind: .default)
        let errOtherCustom = AppIntentError(description: "Other failure")
        let errRetry = AppIntentError(description: "General failure", kind: .retryable)
        let errUnsupported = AppIntentError(description: "Not supported", kind: .unsupported)
        let errUnderlyingDefault = AppIntentError(description: "Wrapped default", underlyingError: SampleUnderlyingError())
        let errUnderlying = AppIntentError(description: "Wrapped", underlyingError: SampleUnderlyingError(), kind: .interventionRequired)
        check(errDefaultOmitted == errDefaultExplicit
              && errDefaultOmitted != errOtherCustom
              && errDefaultOmitted != errRetry
              && errRetry != errUnsupported
              && errUnsupported != errUnderlying
              && errDefaultOmitted != .Unrecoverable.unknown,
              "AppIntentError custom equality distinguishes kind and description key")
        check(errDefaultOmitted.localizedStringResource.key == "General failure"
              && errDefaultOmitted.description == "General failure"
              && errUnderlyingDefault == AppIntentError(description: "Wrapped default", kind: .default)
              && errUnderlying.localizedStringResource.key == "Wrapped"
              && errUnderlying.description == "Wrapped",
              "AppIntentError custom initializers preserve description and default kind")

        let signin = AppIntentError.UserActionRequired.signin
        check(signin.localizedStringResource.key == "SIGNIN_ERROR"
              && signin.localizedStringResource.table == "PrebuiltAppIntentErrorMessages"
              && String(localized: signin.localizedStringResource) == "You need to be signed in to complete this action"
              && signin.description == "AppIntent encountered the following predefined error: "
                 + "You need to be signed in to complete this action",
              "AppIntentError predefined key, table, text and description")
        check(AppIntentError.restartPerform.localizedStringResource.key == "%@"
              && AppIntentError.restartPerform.description == "AppIntent encountered an error.",
              "AppIntentError.restartPerform text")

        // 5. _PrebuiltAppIntentError and _UnrecoverableError
        let preUnknown: any Error = _UnrecoverableError.unknownError
        let preMissing: any Error = _UnrecoverableError.entityNotFound
        let preDenied: any Error = _UnrecoverableError.actionNotAllowed
        check(_UnrecoverableError.unknownError != _UnrecoverableError.entityNotFound
              && _UnrecoverableError.entityNotFound != _UnrecoverableError.actionNotAllowed
              && preUnknown is _PrebuiltAppIntentError
              && preMissing is _PrebuiltAppIntentError
              && preDenied is _PrebuiltAppIntentError,
              "_UnrecoverableError exposes distinct _PrebuiltAppIntentError Error values")

        print(failures == 0 ? "PASS all" : "FAIL \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
