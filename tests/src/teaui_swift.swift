// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// TeaUI Swift types, extensions, Objective-C stubs, and exported symbol checks.

import CoreGraphics
import Darwin
import Dispatch
import Foundation
import ObjectiveC
import TeaFoundation
import TeaSettings
import TeaUI
import UIKit
#if HAVE_SWIFTUI
import SwiftUI
#endif

var failures = 0
var released = 0
var actions = 0

func expect(_ ok: Bool, _ what: String) {
    if !ok {
        print("FAIL: \(what)")
        failures += 1
    }
}

// The rows that a source keeps, which are private to the framework.
func entries(_ source: DebugDataSource) -> [(title: String, model: DebugModel)] {
    var mirror: Mirror? = Mirror(reflecting: source)
    while let current = mirror {
        if let child = current.children.first(where: { $0.label == "_entries" }),
           let entries = child.value as? [(title: String, model: DebugModel)] {
            return entries
        }
        mirror = current.superclassMirror
    }
    return []
}

class Source: DebugDataSource {
    var added: [String] = []

    required override init() {
        super.init()
    }

    override func add(_ title: String, _ model: DebugModel) {
        added.append(title)
        super.add(title, model)
    }

    deinit {
        released += 1
    }
}

func name(of model: DebugModel) -> String {
    switch model {
    case .dataSource(let source): return "dataSource \(entries(source).count)"
    case .modalPopover(let make): return "modalPopover \(make().title ?? "")"
    case .bool(let value): return "bool \(value)"
    case .page(let make): return "page \(make().title ?? "")"
    case .label(let text): return "label \(text ?? "none")"
    case .modal(let make): return "modal \(make().title ?? "")"
    case .action(let run):
        run()
        return "action"
    @unknown default: return "unknown"
    }
}

func controller(_ title: String) -> () -> UIViewController {
    return {
        let controller = UIViewController()
        controller.title = title
        return controller
    }
}

func useSubclass() {
    let type: Source.Type = Source.self
    let source = type.init()
    // Through the base class, as a caller of the framework sees it.
    let base: DebugDataSource = source
    let child = Source()
    base.add("a", .dataSource(child))
    base.add("b", .modalPopover(controller("x")))
    base.add("c", .bool(true))
    base.add("d", .page(controller("y")))
    base.add("e", .label("text"))
    base.add("f", .label(nil))
    base.add("g", .modal(controller("z")))
    base.add("h", .action({ actions += 1 }))
    let titles = ["a", "b", "c", "d", "e", "f", "g", "h"]
    expect(source.added == titles, "the override saw \(source.added)")
    let kept = entries(base)
    expect(kept.map { $0.title } == titles, "kept titles \(kept.map { $0.title })")
    let names = kept.map { name(of: $0.model) }
    expect(names == ["dataSource 0", "modalPopover x", "bool true", "page y", "label text", "label none", "modal z",
                     "action"], "kept models \(names)")
    expect(actions == 1, "the action ran \(actions) times")
}

useSubclass()
expect(released == 2, "\(released) of 2 sources were released")

let plain = DebugDataSource()
plain.add("one", .bool(false))
expect(entries(plain).count == 1, "the base class kept \(entries(plain).count) entries")

// UIKit / CoreGraphics / Foundation extensions
expect(UIRectCorner([]).isEmpty, "empty UIRectCorner")
expect(!UIRectCorner.topLeft.isEmpty, "non-empty UIRectCorner")
let rootVC = UIViewController()
expect(rootVC.topPresentedViewController === rootVC, "topPresentedViewController self")
expect(!(NSNotification.Name.appDidLoseFrontmost.rawValue as String).isEmpty, "appDidLoseFrontmost non-empty")
expect(!(NSNotification.Name.appDidBecomeFrontmost.rawValue as String).isEmpty, "appDidBecomeFrontmost non-empty")
expect(UIInterfaceOrientation.portrait.description == "portrait", "portrait description")
expect(UIInterfaceOrientation.landscapeLeft.description == "landscapeLeft", "landscapeLeft description")
let rect = CGRect(x: 10, y: 20, width: 100, height: 40)
expect(rect.adding(minY: 5) == CGRect(x: 10, y: 25, width: 100, height: 40), "CGRect.adding(minY:)")
expect(rect.center == CGPoint(x: 60, y: 40), "CGRect.center")
expect(!UIDevice.isSlow, "UIDevice.isSlow")
_ = UIColor.cellSelectionTintColor
expect(UIWindow.keyWindowScene == nil, "initial keyWindowScene nil")

// UITableView register / dequeue
final class SampleCell: UITableViewCell {}
let tableView = UITableView(frame: CGRect(x: 0, y: 0, width: 200, height: 100), style: .plain)
tableView.register(cell: SampleCell.self, name: "sample")
let dequeued = tableView.dequeue(cell: SampleCell.self, at: IndexPath(row: 0, section: 0), name: "sample")
expect(type(of: dequeued) == SampleCell.self, "UITableView dequeue SampleCell")

// UIWindow.registerKeyWindowSceneNotification firing, idempotency, and dealloc cleanup
var sceneReads = 0
var windowDeallocated = false
final class ObservedWindow: UIWindow {
	override var windowScene: UIWindowScene? {
		get {
			sceneReads += 1
			return super.windowScene
		}
		set {
			super.windowScene = newValue
		}
	}
	deinit {
		windowDeallocated = true
	}
}
autoreleasepool {
	let transientWin = ObservedWindow(frame: CGRect(x: 0, y: 0, width: 50, height: 50))
	transientWin.registerKeyWindowSceneNotification()
	transientWin.registerKeyWindowSceneNotification()
	NotificationCenter.default.post(name: NSNotification.Name(rawValue: "UIWindowDidBecomeKeyNotification"), object: transientWin)
}
expect(sceneReads == 1, "keyWindowScene observer fired once despite double registration (\(sceneReads))")
expect(windowDeallocated, "ObservedWindow deallocated without retain cycle")

// TeaSettings extensions & UISettingProperty
expect(SettingReader.shared.read(Settings.Blueprint.Impressions.scrollDelta) == 0.0, "scrollDelta default")
expect(SettingReader.shared.read(Settings.Container.testSuite) == .none, "testSuite default")
#if HAVE_SWIFTUI
let testSetting = Setting<Int>("teaui.test.prop.\(getpid())", defaultValue: 7, domain: .standard, access: .public)
let prop = UISettingProperty(testSetting)
expect(prop.wrappedValue == 7, "UISettingProperty initial")
prop.wrappedValue = 42
expect(prop.wrappedValue == 42, "UISettingProperty updated")
let binding = prop.projectedValue
binding.wrappedValue = 99
expect(prop.wrappedValue == 99, "UISettingProperty binding write")
UserDefaults.standard.removeObject(forKey: "teaui.test.prop.\(getpid())")
#endif

// Debug UI
let debugBundle = DebugBundle(bundle: Bundle.main)
_ = debugBundle.name
_ = debugBundle.displayVersion
var debugItemRan = 0
let debugItem = DebugItem(title: "Run", model: .action({ debugItemRan += 1 }))
expect(debugItem.label == "Run" && debugItem.isEnabled, "DebugItem label/enabled")
if case .button(_, _, let run) = debugItem.cellStyle {
	run()
}
expect(debugItemRan == 1, "DebugItem action ran")

// Container & scene
final class SampleService {}
final class SampleAssembly: AssemblyType {
	func load(in container: ProxyContainer) {
		container.public.register(SampleService.self, name: nil) { _ in SampleService() }.inScope(.singleton)
	}
}
let pool = SingletonPool()
let manager = ContainerManager(singletonPool: pool, bundleAssemblies: [FrameworkAssembly()], assemblies: [SampleAssembly()])
let appC1 = manager.container(for: .application)
let appC2 = manager.container(for: .application)
let sceneC = manager.container(for: .scene)
expect(appC1 === appC2, "application container reused")
expect(sceneC !== appC1, "scene container distinct")
let s1 = appC1.resolver.resolve(SampleService.self)
let s2 = sceneC.resolver.resolve(SampleService.self)
expect(s1 != nil && s1 === s2, "singleton shared across scopes")

// Re-entrant ContainerManager.container(for: .application) must not deadlock and must return the same winner
final class ReentrantAssembly: AssemblyType {
	weak var manager: ContainerManager?
	var reentered = false
	var inner: Container?
	func load(in container: ProxyContainer) {
		if !reentered, let m = manager {
			reentered = true
			inner = m.container(for: .application)
		}
	}
}
let reentrant = ReentrantAssembly()
let reentrantManager = ContainerManager(singletonPool: SingletonPool(), bundleAssemblies: [], assemblies: [reentrant])
reentrant.manager = reentrantManager
let outer = reentrantManager.container(for: .application)
expect(reentrant.reentered && reentrant.inner === outer, "ContainerManager re-entrant assembly returned single winner")

let bootstrapper = Bootstrapper()
let bsSem = DispatchSemaphore(value: 0)
var bsOrder = 0
bootstrapper.afterBootstrap(on: DispatchQueue.global()) {
	bsOrder += 1
	bsSem.signal()
}
expect(bsOrder == 0, "afterBootstrap deferred until startBootstrapping")
let win = UIWindow(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
bootstrapper.startBootstrapping(window: win, shouldOnboard: false, shouldCollapseSidebar: true, defaultWindowSize: CGSize(width: 640, height: 480))
expect(bsSem.wait(timeout: .now() + 2) == .success && bsOrder == 1, "afterBootstrap ran")
expect(win.frame.size == CGSize(width: 640, height: 480), "bootstrapper set defaultWindowSize")
let bsSem2 = DispatchSemaphore(value: 0)
bootstrapper.afterBootstrap(on: DispatchQueue.global()) {
	bsOrder += 1
	bsSem2.signal()
}
expect(bsSem2.wait(timeout: .now() + 2) == .success && bsOrder == 2, "afterBootstrap immediate after bootstrap")

let monitor = AppMonitor()
monitor.trigger(event: .didFinishLaunching)
let _ = SceneProvider()
let _ = AppBackgroundTaskManager()
let _ = StateRestoreController(timeWindow: 60, isStateRestorationEnabled: true, shouldAlwaysAllowStateRestoration: false)

// Commands & Radar
struct DummyTracker: CommandTracker {}
struct DummyResolver: RadarAttachmentResolverType {}
let comp = RadarComponent(componentName: "Test", componentIdentifier: "1", componentVersion: "1.0")
let radar = Radar(
	component: comp,
	title: "Issue",
	includeDevicePrefixInTitle: false,
	description: "Details",
	attachments: [.screenshot(`_`: nil), .data(Data([1, 2]), "a.bin", "application/octet-stream")],
	diagnostics: .unknown
)
let _ = Commands.reportRadar
let _ = RadarCommandHandler(component: comp, attachmentResolver: DummyResolver(), sceneProvider: SceneProvider())
let _ = CommandExecutionSource(location: .contextMenu, tracker: DummyTracker(), sourceView: nil, sourceRect: nil, sourceItem: nil, onExecute: nil)
_ = radar

// Navigation, shortcuts, user activities, debounce, JSONText
var navSeen: [String] = []
let stackNav = StackNavigator<String>()
stackNav.onNavigationStart { navSeen.append($0) }
let anyNav = AnyNavigator(base: stackNav)
do {
	try anyNav.navigateWithoutAnimation(to: "home")
} catch {
	expect(false, "navigateWithoutAnimation threw")
}
expect(navSeen == ["home"], "AnyNavigator -> StackNavigator")

final class TestShortcutHandler: ShortcutItemHandlerType {
	let patterns = [ShortcutItemHandlerPattern(predicate: { $0.type == "open" })]
	var handled = 0
	func handle(shortcutItem: UIApplicationShortcutItem, for match: ShortcutItemHandlerMatch) -> Bool {
		handled += 1
		return true
	}
}
let shortcutMgr = ShortcutItemHandlerManager()
let sh = TestShortcutHandler()
shortcutMgr.add(sh)
let matchItem = UIApplicationShortcutItem(type: "open", localizedTitle: "Open")
let missItem = UIApplicationShortcutItem(type: "other", localizedTitle: "Other")
expect(shortcutMgr.handle(shortcutItem: matchItem) && sh.handled == 1, "shortcut matched")
expect(!shortcutMgr.handle(shortcutItem: missItem) && sh.handled == 1, "shortcut missed")

let uaMgr = UserActivityHandlerManager()
let ua = NSUserActivity(activityType: "org.darlinghq.test")
expect(!uaMgr.handle(userActivity: ua), "UserActivityHandlerManager.handle default false")
_ = uaMgr.handleAsync(userActivity: ua)

struct SamplePayload: Encodable { let key: String }
let jt = JSONText(SamplePayload(key: "val"))
let jtMirror = Mirror(reflecting: jt).children.first(where: { $0.label == "text" })?.value as? String
expect(jtMirror?.contains("\"key\"") == true && jtMirror?.contains("\"val\"") == true, "JSONText encoded JSON")
let _ = JSONTextViewController(jsonText: jt)
let _ = CardViewPresentationState.expanded
let _ = URLHandlerRoute.openURL
let _ = AppURLContext()

// Debounce coalescing + non-finite/negative delay normalization
var debounceRuns = 0
var debounceFinished = 0
let debouncer = Debounce<Int>(delay: 0.02) {
	debounceRuns += 1
	return debounceRuns
}
debouncer.run { debounceFinished += 1 }
debouncer.run { debounceFinished += 10 }
RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.15))
expect(debounceRuns == 1 && debounceFinished == 10, "Debounce coalesced to latest run (\(debounceRuns), \(debounceFinished))")

var infRan = false
let infDebouncer = Debounce<Void>(delay: .infinity) { infRan = true }
infDebouncer.run {}
RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
expect(infRan, "Debounce normalized .infinity delay instead of hanging")

// Objective-C stub classes and notification constant
for className in ["TSAppMonitor", "TUAssembly", "TUKeyboardInputMonitor", "TUWindowRestorationManager"] {
	guard let type = NSClassFromString(className) as? NSObject.Type else {
		expect(false, "no class \(className)")
		continue
	}
	let message = NSSelectorFromString("darlingTestUnknownMessage")
	let fromObject = unsafeBitCast(type.init().perform(message), to: UInt.self)
	let fromClass = unsafeBitCast((type as AnyObject).perform(message), to: UInt.self)
	expect(fromObject == 0 && fromClass == 0, "\(className) answered an unknown message")
}

// Verify key exported mangled Swift symbols via dlsym
let swiftNames = [
	"$s11TeaSettings0B0C0A2UIE9BlueprintV11ImpressionsV11scrollDeltaAA7SettingCySdGvgZ",
	"$s11TeaSettings0B0C0A2UIE9ContainerV9testSuiteAA7SettingCyAF04TestF0OGvgZ",
	"$s11TeaSettings0B0C0A2UIE9ContainerV9TestSuiteOAA8SettableADMc",
	"$s5TeaUI10AppMonitorC7trigger5eventyAA0cD5EventO_tF",
	"$s5TeaUI10DebugModelO10dataSourceyAcA0c4DataF0CcACmFWC",
	"$s5TeaUI11DebugBundleV6bundleACSo8NSBundleC_tcfC",
	"$s5TeaUI11DebugWindowC13debugDelegateAA0cdF0_pSgvs",
	"$s5TeaUI12AnyNavigatorV4baseACyxGqd___tc3ActQyd__RszAA0D0Rd__lufC",
	"$s5TeaUI12BootstrapperC14afterBootstrap2on3runySo17OS_dispatch_queueC_yyctF",
	"$s5TeaUI12BootstrapperC18startBootstrapping6window13shouldOnboard0G15CollapseSidebar17defaultWindowSizeySo8UIWindowC_S2bSo6CGSizeVSgtF",
	"$s5TeaUI13SceneProviderCAA0cD4TypeAAWP",
	"$s5TeaUI14StackNavigatorCyxGAA0D0AAMc",
	"$s5TeaUI15DebugDataSourceC3addyySS_AA0C5ModelOtFTj",
	"$s5TeaUI15MenuManagerTypeMp",
	"$s5TeaUI15RadarAttachmentO10screenshotyACSo8UIWindowCSg_tcACmFWC",
	"$s5TeaUI16ContainerManagerC9container3for0A10Foundation0C0CAA0C5ScopeO_tF",
	"$s5TeaUI17CommandCenterTypeP8register7handler3foryqd_0__AA0C0Cyqd__Gt0C7ContextQyd_0_Rsd__AA0c7HandlerE0Rd_0_r0_lFTj",
	"$s5TeaUI17FrameworkAssemblyC0A10Foundation06BundleD4TypeAAMc",
	"$s5TeaUI19RadarCommandHandlerCAA0dE4TypeAAWP",
	"$s5TeaUI22CommandExecutionSourceC8location7tracker10sourceView0H4Rect0H4Item9onExecuteAcA0cD8LocationO_AA0C7Tracker_pSo6UIViewCSgSo6CGRectVSgSo031UIPopoverPresentationControllereK0_pSgyAA8CommandsC_AA0C15ContextProviderVtcSgtcfc",
	"$s5TeaUI24AppBackgroundTaskManagerC0A10Foundation0deF4TypeAAMc",
	"$s5TeaUI26ShortcutItemHandlerManagerC6handle08shortcutD0SbSo013UIApplicationcD0C_tF",
	"$s5TeaUI26UserActivityHandlerManagerC11handleAsync04userD00A10Foundation7PromiseCySbGSo06NSUserD0C_tF",
	"$s5TeaUI27ContainerEnviromentProviderC10enviroment3for11processInfo0A10Foundation0C0C11EnvironmentOSo13UIApplicationC_So09NSProcessI0CtF",
	"$s5TeaUI8CommandsC11reportRadarAA7CommandCyAA0E0VGvgZ",
	"$s5TeaUI8DebounceC3run8finishedyyyc_tF",
	"$s5TeaUI9DebugItemV0A8Settings9GroupableAAMc",
	"$s5TeaUI9NavigatorPAAE24navigateWithoutAnimation2toy3ActQz_tKF",
	"$sSo11UITableViewC5TeaUIE7dequeue4cell2at4namexxm_10Foundation9IndexPathVSSSgtSo0aB4CellCRbzlF",
	"$sSo6CGRectV5TeaUIE6adding4minYAB12CoreGraphics7CGFloatV_tF",
	"$sSo8UIWindowC5TeaUIE14keyWindowSceneSo0aF0CSgvsZ",
	"OBJC_METACLASS_$__TtC5TeaUI13SceneDelegate",
]
for swiftName in swiftNames {
	expect(dlsym(UnsafeMutableRawPointer(bitPattern: -2), swiftName) != nil, "no \(swiftName)")
}
#if HAVE_SWIFTUI
for swiftName in [
	"$s5TeaUI17UISettingPropertyV12wrappedValuexvg",
	"$s5TeaUI17UISettingPropertyV12wrappedValuexvs",
	"$s5TeaUI17UISettingPropertyV14projectedValue05SwiftB07BindingVyxGvg",
	"$s5TeaUI17UISettingPropertyVyACyxG0A8Settings7SettingCyxGcfC",
] {
	expect(dlsym(UnsafeMutableRawPointer(bitPattern: -2), swiftName) != nil, "no \(swiftName)")
}
#endif

let symbol = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "TUDidFinishRestoringWindowsNotification")
if let symbol = symbol {
	let value = symbol.load(as: NSString.self)
	expect(!(value as String).isEmpty, "the notification name is empty")
} else {
	expect(false, "no TUDidFinishRestoringWindowsNotification")
}

print(failures == 0 ? "PASS" : "FAIL (\(failures))")
exit(failures == 0 ? 0 : 1)
