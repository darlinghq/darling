// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the Swift names of NewsArticles, NewsFeed and NewsUI2, from a module of its own: the types can be
// made, the protocols can be adopted and used through TeaFoundation's container.

import Foundation
import NewsArticles
import NewsFeed
import NewsUI2
import TeaFoundation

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

if failures == 0 {
	print("PASS news ui swift")
}
exit(failures == 0 ? 0 : 1)
