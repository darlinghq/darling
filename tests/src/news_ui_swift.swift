// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the Swift names of NewsArticles, NewsFeed and NewsUI2, from a module of its own: the types can be
// made, the protocols can be adopted and used through TeaFoundation's container.

import Foundation
import NewsArticles
import NewsFeed
import NewsUI2
import ObjectiveC
import TeaFoundation
import UIKit

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

final class Pantry {}

struct OwnAssembly: AssemblyType {
	func load(in container: ProxyContainer) {
		container.public.register(Pantry.self, name: nil) { _ in Pantry() }
	}
}

struct OwnBundleAssembly: BundleAssemblyType {}

struct OwnProvider: ProxyContainerProvider {
	func createSceneContainer() -> Any { "scene" }
	func createCarPlaySceneContainer() -> Any { "car" }
	var assemblies: [AssemblyType] { [OwnAssembly()] }
	var bundleAssemblies: [BundleAssemblyType] { [OwnBundleAssembly()] }
}

// Generic, so that every call goes through the witness table.
func useProvider<Provider: ProxyContainerProvider>(_ provider: Provider) {
	expect(provider.createSceneContainer() as? String == "scene", "createSceneContainer")
	expect(provider.createCarPlaySceneContainer() as? String == "car", "createCarPlaySceneContainer")
	expect(provider.assemblies.count == 1, "assemblies")
	expect(provider.bundleAssemblies.count == 1, "bundleAssemblies")
}

struct OwnSession: BundleSessionManagerType {}
struct OwnDetection: BundleSubscriptionDetectionManagerType {}
struct OwnActivity: SportsLiveActivityManagerType {}

// SportsLiveActivityManager is made with one. Nothing calls it.
final class OwnSceneStates: SceneStateManagerType {
	func sceneWillConnectToSession(withOptions: SceneConnectionOptions) {}
	func sceneDidDisconnect() {}
	func didBecomeActive() {}
	func didBecomeActive(with: URL?, sourceApplication: String?, sceneID: String) {}
	func willResignActive() {}
	func didEnterBackground() {}
	func willEnterForeground() {}
	func add(monitor: SceneStateMonitor) -> Disposable { fatalError("unused") }
}

useProvider(OwnProvider())

let articles: any AssemblyType = NewsArticles.CookingAssembly()
let feed: any AssemblyType = NewsFeed.CookingAssembly()
let container = Container(assemblies: [articles, feed, OwnAssembly()])
expect(container.resolver.resolve(Pantry.self) != nil, "the container still resolves what the test registered")

let activities: [any SportsLiveActivityManagerType] = [SportsLiveActivityManager(sceneStateManager: OwnSceneStates()), OwnActivity()]
expect(activities.first is SportsLiveActivityManager, "SportsLiveActivityManager as its protocol")

// Opaque existentials have a three-word buffer, the type and the witness table.
let opaque = 5 * MemoryLayout<Int>.size
expect(MemoryLayout<any BundleSessionManagerType>.size == opaque, "BundleSessionManagerType is class-bound")
expect(MemoryLayout<any BundleSubscriptionDetectionManagerType>.size == opaque, "BundleSubscriptionDetectionManagerType is class-bound")
expect(MemoryLayout<any SportsLiveActivityManagerType>.size == opaque, "SportsLiveActivityManagerType is class-bound")
let managers: [Any] = [OwnSession() as any BundleSessionManagerType, OwnDetection() as any BundleSubscriptionDetectionManagerType]
expect(managers.count == 2, "conforming types")

// Neither type has a public initializer; both are empty here.
expect(MemoryLayout<BundleSession>.size == 0, "BundleSession holds something")
let handler = unsafeBitCast((), to: AudioAppIntentHandler.self)
handler.handleAudioPlayback(for: "an identifier")
handler.pause()

// NewsUI2.SceneDelegate resolves by Info.plist class name and connects a startup split-view window.
expect(NSClassFromString("NewsUI2.SceneDelegate") === SceneDelegate.self, "NSClassFromString resolves NewsUI2.SceneDelegate")
let sceneDelegate = SceneDelegate()
expect(sceneDelegate.responds(to: #selector(UIWindowSceneDelegate.scene(_:willConnectTo:options:))),
	"SceneDelegate responds to scene:willConnectToSession:options:")
let env = ProcessInfo.processInfo.environment ?? [:]
if !(env["DISPLAY"] ?? "").isEmpty || !(env["WAYLAND_DISPLAY"] ?? "").isEmpty {
	let archiver = NSKeyedArchiver(requiringSecureCoding: true)
	archiver.finishEncoding()
	if let unarchiver = try? NSKeyedUnarchiver(forReadingFrom: archiver.encodedData),
		let session = ({ () -> UISceneSession? in
			unarchiver.requiresSecureCoding = false
			return UISceneSession(coder: unarchiver)
		})(),
		let options = class_createInstance(UISceneConnectionOptions.self, 0) as? UISceneConnectionOptions
	{
		let windowScene = UIWindowScene(session: session, connectionOptions: options)
		sceneDelegate.scene(windowScene, willConnectTo: session, options: options)
		expect(windowScene.title == "News", "SceneDelegate sets windowScene title to News")
		expect(sceneDelegate.window != nil, "SceneDelegate creates and retains UIWindow")
		if let split = sceneDelegate.window?.rootViewController as? UISplitViewController {
			let primaryNav = split.viewController(for: .primary) as? UINavigationController
			let secondaryNav = split.viewController(for: .secondary) as? UINavigationController
			expect(primaryNav != nil && secondaryNav != nil, "startup split view has primary and secondary columns")
			if let sidebar = primaryNav?.viewControllers.first, let detail = secondaryNav?.viewControllers.first {
				_ = sidebar.view
				_ = detail.view
				expect(detail.title == "Today", "initial News detail section is Today")
				if let table = sidebar.view.subviews.first(where: { $0 is UITableView }) as? UITableView {
					let rows = table.dataSource?.tableView(table, numberOfRowsInSection: 0) ?? 0
					expect(rows == 3, "News sidebar lists 3 sections")
					let light = UITraitCollection(userInterfaceStyle: .light)
					let dark = UITraitCollection(userInterfaceStyle: .dark)
					for row in 0..<rows {
						let index = IndexPath(row: row, section: 0)
						guard let cell = table.dataSource?.tableView(table, cellForRowAt: index),
							let icon = cell.imageView, let label = cell.textLabel
						else {
							expect(false, "News sidebar row \(row) has a cell with an image view and a label")
							continue
						}
						cell.frame = CGRect(x: 0, y: 0, width: 220, height: 44)
						cell.layoutIfNeeded()
						let size = icon.image?.size ?? .zero
						expect(size.width > 0 && size.height > 0, "News sidebar row \(row) has an icon")
						expect((cell.backgroundColor?.cgColor.alpha ?? 0) == 0,
							"News sidebar row \(row) lets the sidebar background through")
						let text: UIColor? = label.textColor
						expect(text?.resolvedColor(with: light) != text?.resolvedColor(with: dark),
							"News sidebar row \(row) text colour follows the interface style")
						let selected = cell.selectedBackgroundView?.backgroundColor
						expect(selected?.resolvedColor(with: light) != selected?.resolvedColor(with: dark),
							"News sidebar row \(row) selected background follows the interface style")
						expect((selected?.cgColor.alpha ?? 0) > 0,
							"News sidebar row \(row) selected background is not clear")
						expect(icon.frame.width > 0 && label.frame.minX >= icon.frame.maxX,
							"News sidebar row \(row) text is right of the icon")
					}
					table.delegate?.tableView?(table, didSelectRowAt: IndexPath(row: 1, section: 0))
					expect(detail.title == "News+", "selecting sidebar row 1 switches detail section to News+")
				} else {
					expect(false, "News sidebar contains UITableView")
				}
			} else {
				expect(false, "startup split view columns have root view controllers")
			}
		} else {
			expect(false, "SceneDelegate sets UISplitViewController as rootViewController")
		}
	} else {
		expect(false, "construct UISceneSession and UISceneConnectionOptions for SceneDelegate test")
	}
}

if failures == 0 {
	print("PASS news ui swift")
}
exit(failures == 0 ? 0 : 1)
