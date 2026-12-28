// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks the parts of GameCenterUI that need no other framework. Exit status 1 when a check fails.
// Build: compile src/GameCenterUI.m and swift/{Achievements,Dashboard,Navigation}.swift as the module
// GameCenterUI, then this file against it.
import AppKit
import GameCenterUI
import GameCenterUIShims

var checks = 0, failures = 0
func check(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}
func texts(_ view: NSView) -> [String] {
    view.subviews.compactMap { ($0 as? NSTextField)?.stringValue }
}

final class Proxy: GameCenterProductNavigationProxy {
    var calls = 0
    func popViewController(animated: Bool) { calls += 1 }
    func pushViewController(_ viewController: NSViewController, animated: Bool) { calls += 1 }
    func showAppProductPage(for identifier: String) { calls += 1 }
}

final class Item: GameLayerNavigationItem {
    let fixed = NavigationButton(frame: .zero)
    override var rightBarButtonItem: NavigationButton? {
        get { fixed }
        set {}
    }
}

_ = NSApplication.shared
let proxy = Proxy()

let item = GameLayerNavigationItem(title: "a", subtitle: "b", hideBackButton: true)
check("item keeps its texts", item.title == "a" && item.subtitle == "b" && item.hideBackButton)
check("item starts without a button", item.rightBarButtonItem == nil)
let button = NavigationButton(frame: .zero)
item.rightBarButtonItem = button
check("item keeps its button", item.rightBarButtonItem === button)
let custom = Item(title: nil, subtitle: nil, hideBackButton: false)
check("a subclass overrides the button", (custom as GameLayerNavigationItem).rightBarButtonItem === custom.fixed)

let metrics = AchievementCard.defaultMetrics
check("metrics are usable", metrics.cardSize.width > 0 && metrics.cardSize.height > 0 && metrics.cornerRadius > 0)
let card = AchievementCard(frame: CGRect(x: 0, y: 0, width: 240, height: 80), metrics: metrics, theme: .vibrant)
check("card has its frame", card.frame == CGRect(x: 0, y: 0, width: 240, height: 80))
check("card has no shadow", card.shadow == nil)
card.alwaysShowShadow = true
check("card shows a shadow", card.shadow != nil)
card.alwaysShowShadow = false
check("card drops the shadow", card.shadow == nil)
card.model = Achievement(title: "First", detail: "Win once", fractionComplete: 0.5)
check("card shows the model", texts(card) == ["First", "Win once"])
check("title is above detail", card.subviews.count == 2 && card.subviews[0].frame.minY >= card.subviews[1].frame.maxY)
card.model = nil
check("card clears the model", texts(card) == ["", ""])

let screens: [BaseViewController] = [
    GameLayerAchievementsViewController(presenter: GameLayerAchievementsPresenter(gameRecord: nil),
                                        navigationProxy: proxy),
    JetDashboardViewController(playerId: "p", navigationProxy: proxy, objectGraph: nil,
                               launchContext: .appStore, request: GKDashboardRequest()),
    PlayerProfileViewController(playerId: nil, navigationProxy: nil, objectGraph: nil),
]
for screen in screens {
    let name = String(describing: type(of: screen))
    check(name + " says it is unavailable", texts(screen.view) == ["Game Center is not available on this system."])
    check(name + " keeps one item", screen.navigationItem === screen.navigationItem)
}
check("screens do not navigate by themselves", proxy.calls == 0)
check("a proxy is not class-bound", MemoryLayout<any GameCenterProductNavigationProxy>.size == 40)

print("SY checks", checks, "failures", failures)
exit(failures == 0 ? 0 : 1)
