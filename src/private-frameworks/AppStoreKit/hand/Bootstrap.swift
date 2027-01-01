// Clean-room hand-written bodies for AppStoreKit BootstrapPendingClosuresHandler, Box, and ASKBootstrapV2.

// members: BootstrapPendingClosuresHandler
private let _lock = NSLock()
private var _completed = Set<Int>()
private var _pending: [(phase: Int, priority: Int, closure: () -> Void)] = []
private static func _phaseKey(_ phase: AppStoreKit.BootstrapPhase) -> Int {
    switch phase {
    case .initialBootstrap: return 0
    case .onboarding: return 1
    case .presentingContent: return 2
    }
}
// end

// body: _$s11AppStoreKit31BootstrapPendingClosuresHandlerCACycfc
// Initialized with empty state.
// end

// body: _$s11AppStoreKit31BootstrapPendingClosuresHandlerC03hasF07pendingSbAA0D5PhaseO_tF
let key = Self._phaseKey(p0)
_lock.lock()
defer { _lock.unlock() }
return _pending.contains { $0.phase == key }
// end

// body: _$s11AppStoreKit31BootstrapPendingClosuresHandlerC14performClosure5after8priority21canPerformImmediately4name9isStartup7closureyAA0D5PhaseO_SiSbSSSgSbyyctF
let key = Self._phaseKey(p0)
_lock.lock()
let alreadyDone = _completed.contains(key)
if !alreadyDone {
    _pending.append((phase: key, priority: p1, closure: p5))
}
_lock.unlock()
if alreadyDone {
    if p2 {
        p5()
    } else {
        DispatchQueue.main.async(execute: p5)
    }
}
// end

// body: _$s11AppStoreKit31BootstrapPendingClosuresHandlerC11didComplete14bootstrapPhaseyAA0dK0O_tF
let key = Self._phaseKey(p0)
_lock.lock()
_completed.insert(key)
let toRun = _pending.filter { $0.phase == key }.sorted { $0.priority > $1.priority }
_pending.removeAll { $0.phase == key }
_lock.unlock()
for item in toRun {
    item.closure()
}
// end

// members: Box
private let _lock = NSLock()
private var _value: T0_0
// end

// body: _$s11AppStoreKit3BoxC5valueACyxGx_tcfc
self._value = p0
// end

// body: _$s11AppStoreKit3BoxC4read4withqd__qd__xXE_tlF
_lock.lock()
defer { _lock.unlock() }
return p0(_value)
// end

// body: _$s11AppStoreKit3BoxC5write4withyyxzXE_tF
_lock.lock()
defer { _lock.unlock() }
p0(&_value)
// end

// members: ASKBootstrapV2
private let _bagProfile: JetEngine.Bag.Profile
private let _bagOfflinePolicy: AppStoreKit.BagOfflinePolicy?
private let _appStateControllerFactory: any AppStoreKit.AppStateControllerFactory
private let _targetType: AppStoreKit.ASKBootstrapV2.TargetType
private let _prerequisites: (JetEngine.BaseObjectGraph) async throws -> [JetEngine.JSStack.Prerequisite]
private var _metricsEventRecorder: (any JetEngine.MetricsEventRecorder)?
// end

// body: _$s11AppStoreKit14ASKBootstrapV2V03appB18TokenServiceClientSSvgZ
// No client name is known.
return ""
// end

// body: _$s11AppStoreKit14ASKBootstrapV2V10bagProfile0F13OfflinePolicy25appStateControllerFactory10targetType13prerequisitesAC9JetEngine3BagV0G0V_AA0shI0VSgAA0aklM0_pAC06TargetO0OSayAI7JSStackC12PrerequisiteOGAI15BaseObjectGraphCYaKctcfC
self._bagProfile = p0
self._bagOfflinePolicy = p1
self._appStateControllerFactory = p2
self._targetType = p3
self._prerequisites = p4
self._metricsEventRecorder = nil
// end

// body: _$s11AppStoreKit14ASKBootstrapV2V24withMetricsEventRecorderyAC9JetEngine0ghI0_pSgF
var copy = self
copy._metricsEventRecorder = p0
return copy
// end

// body: _$s11AppStoreKit14ASKBootstrapV2V5start9JetEngine7PromiseCyAE15BaseObjectGraphCGyF
return JetEngine.Promise<JetEngine.BaseObjectGraph>(error: NSError(
    domain: "AppStoreKit",
    code: 1,
    userInfo: [NSLocalizedDescriptionKey: "The App Store service is unavailable in Darling."]
))
// end
