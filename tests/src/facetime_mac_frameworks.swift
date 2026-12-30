// Tests for ConversationKit, FaceTimeMacHelperCore, FaceTimeMac (and CommunicationsUI when present).

#if canImport(CommunicationsUI)
import CommunicationsUI
#endif
import ConversationKit
import ConversationKitShims
import Darwin
import FaceTimeMac
import FaceTimeMacHelperCore
import Foundation
import UIKit

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

@inline(never) func isMacHelper(_ value: Any) -> Bool { value is any MacHelper }

struct DummySpamCall: SpamModelable {}
final class DummyPowerSaver: PowerSaverManaging {}

@main struct Test {
	static func main() {
		setvbuf(stdout, nil, _IOLBF, 0)

		#if canImport(CommunicationsUI)
		// CommunicationsUI
		var evaluated: [String] = []
		func trace(_ name: String, _ value: String? = nil) -> String? {
			evaluated.append(name)
			return value ?? name
		}
		let macVal = PlatformValue(
			default: trace("default")!,
			iOS: trace("iOS"),
			iPadOS: trace("iPadOS"),
			macOS: trace("macOS"),
			watchOS: trace("watchOS"),
			visionOS: trace("visionOS"),
			tvOS: trace("tvOS")
		)
		expect(macVal == "macOS", "PlatformValue returns macOS value")
		expect(evaluated == ["macOS"], "PlatformValue evaluates only macOS autoclosure")

		evaluated.removeAll()
		let fallbackVal = PlatformValue(
			default: trace("default")!,
			iOS: trace("iOS"),
			macOS: nil
		)
		expect(fallbackVal == "default", "PlatformValue falls back to default when macOS is nil")
		expect(evaluated == ["default"], "PlatformValue evaluates only default on fallback")

		expect(MemoryLayout<GlassDimmingView.GradientValues>.size == 41, "GradientValues size is 41")
		let m = GlassDimmingView.videoMatrix
		expect(m.m11 > 0.79 && m.m11 < 0.81 && m.m44 == 1.0, "videoMatrix has expected diagonal")
		if case .calls = FilterMenuViewModel.Action.calls {
			expect(true, "FilterMenuViewModel.Action.calls matches")
		} else {
			expect(false, "FilterMenuViewModel.Action.calls matches")
		}
		#endif

		// ConversationKit
		expect(!NSNotification.Name.showAddPeople.rawValue.isEmpty, "showAddPeople notification name is non-empty")
		expect(class_getInstanceSize(ReportSpamManager.self) == 56, "ReportSpamManager instance size is 56")
		do {
			let spam = ReportSpamManager()
			spam.reportFaceTimeCallSpam(call: DummySpamCall())
		}
		expect(true, "ReportSpamManager init, call and deinit succeeded")

		// Darling unmeasured stub checks (not yet directly measured on macOS 26)
		let fetcher = RecentsListSuggestionFetcher.shared
		expect(fetcher === RecentsListSuggestionFetcher.shared, "RecentsListSuggestionFetcher.shared is stable singleton")
		fetcher.startLoading()
		let features = Features.shared
		expect(features === Features.shared, "Features.shared is stable singleton")
		expect(!features.lvmEverywhereEnabled && !features.isFaceTimeLaunchPageEnabled, "Features flags default to false")
		expect(dlsym(UnsafeMutableRawPointer(bitPattern: -2), "OBJC_CLASS_$_CNKFeatures") != nil,
			"OBJC_CLASS_$_CNKFeatures symbol is exported")
		let cnkClass: AnyClass? = NSClassFromString("CNKFeatures")
		expect(cnkClass != nil, "CNKFeatures class exists")
		if let cls = cnkClass as? NSObject.Type {
			let sel = NSSelectorFromString("darlingUnknownTestSelector")
			// Darling imports perform(_:) as non-optional Unmanaged<AnyObject>, unlike macOS Unmanaged<AnyObject>?.
			let clsRet: UnsafeRawPointer? = unsafeBitCast(cls.perform(sel), to: UnsafeRawPointer?.self)
			expect(clsRet == nil, "CNKFeatures class forwards unknown selector to nil")
			let obj = cls.init()
			let instRet: UnsafeRawPointer? = unsafeBitCast(obj.perform(sel), to: UnsafeRawPointer?.self)
			expect(instRet == nil, "CNKFeatures instance forwards unknown selector to nil")
		} else {
			expect(false, "CNKFeatures inherits from NSObject")
		}

		// ConversationKit full-screen status & controls stubs (GUESS, unmeasured on macOS 26)
		let fakeCallCenter = unsafeBitCast(NSObject() as AnyObject, to: TUCallCenter.self)
		let videoProvider = VideoStatusProvider(callCenter: fakeCallCenter)
		let statusVMNilProvider = CallControlsFullScreenStatusViewModel(
			powerSaverManager: DummyPowerSaver(),
			videoStatusProvider: nil
		)
		expect(statusVMNilProvider.view == nil, "CallControlsFullScreenStatusViewModel accepts nil videoStatusProvider")
		let statusVM = CallControlsFullScreenStatusViewModel(
			powerSaverManager: DummyPowerSaver(),
			videoStatusProvider: videoProvider
		)
		expect(statusVM.view == nil, "CallControlsFullScreenStatusViewModel.view starts nil")
		autoreleasepool {
			let statusView = CallControlsFullScreenStatusView(frame: .zero)
			statusVM.view = statusView
			withExtendedLifetime(statusView) {
				expect(statusVM.view != nil, "CallControlsFullScreenStatusViewModel.view stores assigned view")
				statusVM.view?.update(statusLayoutGuide: UILayoutGuide())
			}
		}
		expect(statusVM.view == nil, "CallControlsFullScreenStatusViewModel.view is weak and clears on deinit")
		statusVM.startObservingStatesIfNeeded()
		let buttonsVC = ButtonsStackViewController(
			isFrontFacingOrExternal: { _ in false },
			updateVideoLayers: { _ in }
		)
		expect(buttonsVC.view != nil, "ButtonsStackViewController is a UIViewController with a view")

		// FaceTimeMacHelperCore & FaceTimeMac
		expect(MemoryLayout<AlertConfiguration>.size == 88 && MemoryLayout<AlertConfiguration>.alignment == 8, "AlertConfiguration is 88 bytes align 8")
		expect(isMacHelper(MacHelperBundle.shared), "MacHelperBundle.shared conforms to MacHelper")
		expect(URL(string: "tel:+15555550100")!.isTelephonyURL, "tel URL recognized")
		expect(URL(string: "TEL:12345")!.isTelephonyURL, "TEL uppercase URL recognized")
		expect(!URL(string: "https://example.com")!.isTelephonyURL, "https is not tel URL")

		let sampleUUID = UUID()
		let vmURL = URL(string: "vmshow://message?uuid=\(sampleUUID.uuidString)")!
		expect(vmURL.isPhoneAppVoicemailURL, "vmshow URL recognized")
		expect(vmURL.voicemailMessageUUID == sampleUUID, "voicemailMessageUUID parses uuid query item")
		let baseVM = URL(string: "vmshow://message")!
		let relVM = URL(string: "?uuid=\(sampleUUID.uuidString)", relativeTo: baseVM)!
		expect(relVM.isPhoneAppVoicemailURL && relVM.voicemailMessageUUID == sampleUUID, "relative vmshow URL resolves against base")
		expect(URL(string: "https://example.com/?uuid=\(sampleUUID.uuidString)")!.voicemailMessageUUID == nil, "non-vmshow URL yields nil UUID")
		expect(!URL(string: "https://facetime.apple.com/join")!.isFaceTimeAppViewLinkDetailsURL, "isFaceTimeAppViewLinkDetailsURL returns false")
		expect(NSNotification.Name.recentsBecameVisible.rawValue == "recentsBecameVisible", "recentsBecameVisible text matches")

		let expectedOpenURLSize = MemoryLayout<URL>.size + 5
		expect(MemoryLayout<OpenURL>.size == expectedOpenURLSize, "OpenURL size is URL.size + 5 (\(MemoryLayout<OpenURL>.size) vs \(expectedOpenURLSize))")
		let _ = OpenURL(url: vmURL, isLaunchUrl: true, hasNoPromptEntitlement: false, hasCallLaunchEntitlement: false, isFromTrustedProcess: false)
		expect(LaunchContext.shared === LaunchContext.shared, "LaunchContext.shared is a singleton")
		expect(class_getInstanceSize(LaunchByUrlMonitor.self) == 40, "LaunchByUrlMonitor instance size is 40")
		let monitor = LaunchByUrlMonitor()
		expect(!monitor.isReceivedWithLaunchPayload(url: vmURL), "LaunchByUrlMonitor returns false for URL")
		expect(!monitor.isReceivedWithLaunchPayload(userActivity: NSUserActivity(activityType: "com.example.test")), "LaunchByUrlMonitor returns false for userActivity")

		let prevTop = Defaults.shared.isAlwaysOnTop
		Defaults.shared.isAlwaysOnTop = !prevTop
		expect(Defaults.shared.isAlwaysOnTop == !prevTop, "Defaults.isAlwaysOnTop round-trips")
		Defaults.shared.isAlwaysOnTop = prevTop

		let menuBar = MenuBar(appMode: .phone) {}
		let _ = menuBar.videoMenuHandler
		expect(true, "MenuBar initializes with AppMode.phone")
		let recents1 = DockMenuBuilder.shared.recentsController
		let recents2 = DockMenuBuilder.shared.recentsController
		expect(recents1 === recents2, "DockMenuBuilder.recentsController returns cached FTRecentsController")
		let stubRet: UnsafeRawPointer? = unsafeBitCast(recents1.perform(NSSelectorFromString("darlingUnknownTestSelector")), to: UnsafeRawPointer?.self)
		expect(stubRet == nil, "FTRecentsController stub forwards unknown selectors")
		expect(!MacDockMenuItemsProvider.dockMenuItemType.isEmpty && !MacDockMenuItemsProvider.callIdentifierKey.isEmpty, "MacDockMenuItemsProvider keys non-empty")

		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
