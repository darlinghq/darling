// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the startup tasks and state managers of TeaFoundation. The framework has no public
// documentation, so this checks what Darling decided.

import Foundation
import TeaFoundation

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

var log: [String] = []

struct Task: StartupTaskType {
	let name: String
	let executionPhase: StartupTaskExecutionPhase

	func run() -> Promise<()> {
		log.append(name)
		return Promise(value: ())
	}
}

final class Scene: SceneStateMonitor {
	func sceneDidBecomeActive(with url: URL?, sourceApplication: String?, sceneID: String) {
		log.append("active \(sceneID)")
	}

	func sceneWillResignActive(with sceneID: String) {
		log.append("resign \(sceneID)")
	}

	func sceneDidEnterBackground() {
		log.append("background")
	}
}

final class Application: ApplicationStateMonitor {
	func applicationDidEnterBackground() {
		log.append("application background")
	}
}

final class Phases: ScenePhaseObserver {
	func scenePhaseChanged(old: ScenePhase, new: ScenePhase) {
		log.append("\(old) to \(new)")
	}
}

let resolver = Container(assemblies: []).resolver

let startup = resolver.resolve(StartupTaskManager.self)!
startup.onStartup(run: Task(name: "first", executionPhase: .didFinishLaunching))
startup.onStartup(run: Task(name: "other", executionPhase: .afterLaunching))
startup.onStartup(run: Task(name: "second", executionPhase: .didFinishLaunching))
startup.startAllTasks(launchOptions: nil, phase: .didFinishLaunching)
expect(log == ["first", "second"], "the tasks of one phase in order: \(log)")

log = []
let scenes = resolver.resolve(SceneStateManagerType.self)!
let watching = scenes.add(monitor: Scene())
scenes.didBecomeActive(with: nil, sourceApplication: nil, sceneID: "s")
scenes.willResignActive()
scenes.didEnterBackground()
watching.dispose()
scenes.didEnterBackground()
expect(log == ["active s", "resign s", "background"], "scene messages: \(log)")

log = []
let application = resolver.resolve(ApplicationStateManagerType.self)!
_ = application.add(monitor: Application())
application.applicationDidFinishLaunching(withOptions: nil)
application.didEnterBackground()
application.willEnterForeground()
expect(log == ["application background"], "application messages: \(log)")

log = []
let phases = resolver.resolve(ScenePhaseManagerType.self)!
_ = phases.addObserver(Phases())
phases.onChange(old: .inactive, new: .active)
expect(log == ["inactive to active"], "scene phase: \(log)")

var fetch: BackgroundFetchResult?
var notification: RemoteNotificationFetchResult?
var active = false
resolver.resolve(BackgroundFetchManager.self)!.performBackgroundFetch().then(on: zalgo) { fetch = $0 }
let remote = resolver.resolve(RemoteNotificationManager.self)!
remote.handleRemoteNotification(userInfo: [:]).then(on: zalgo) { notification = $0 }
remote.whenActive { active = true }
RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.1))
expect(fetch == .noData && notification == .noData && active, "there is nothing to fetch")

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
