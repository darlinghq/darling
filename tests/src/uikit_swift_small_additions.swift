// Copyright (C) 2026 Lubos Dolezel
//
// Small parts of UIKit's Swift API: menu elements, bar button items, trait comparison and registration, scene
// activation requests, spring animations and the paragraph style attribute. The expectations hold on macOS 26.7.3
// (Mac Catalyst). Creates views, so it needs a display.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String) {
    if !condition {
        print("FAIL \(what)")
        failures += 1
    }
}

final class Target: NSObject {
    @objc func act() {}
}

struct Custom: UITraitDefinition {
    static let defaultValue = 0
}

struct Pair: Equatable {
    var value = 0
}

struct Opaque {
    var value = 0
}

final class Object {}

struct CustomOpaque: UITraitDefinition {
    static let defaultValue = Opaque()
}

struct CustomObject: UITraitDefinition {
    static let defaultValue: Object? = nil
}

struct CustomPair: UITraitDefinition {
    static let defaultValue = Pair()
}

MainActor.assumeIsolated {
    // The older form of the entry point.
    let main: (Int32, UnsafeMutablePointer<UnsafeMutablePointer<Int8>>?, String?, String?) -> Int32 = UIApplicationMain
    _ = main // It starts an application, so it is only bound.

    let one = UIGraphicsImageRenderer(size: CGSize(width: 2, height: 2)).image { _ in }
    let two = UIGraphicsImageRenderer(size: CGSize(width: 3, height: 3)).image { _ in }
    let action = UIAction(title: "T", subtitle: "S", image: one, selectedImage: two, identifier: UIAction.Identifier("id"),
                          discoverabilityTitle: "D", attributes: .destructive, state: .on) { _ in }
    check(action.title == "T" && action.subtitle == "S" && action.discoverabilityTitle == "D", "action texts")
    check(action.image?.size.width == 2 && action.selectedImage?.size.width == 3, "action images")
    check(action.identifier.rawValue == "id" && action.attributes == .destructive && action.state == .on, "action state")
    let copy = action.copy() as! UIAction
    check(copy.subtitle == "S" && copy.selectedImage?.size.width == 3, "copied action")
    check(UIAction(title: "A", subtitle: "B") { _ in }.subtitle == "B", "action with a subtitle")

    let selector = #selector(Target.act)
    let command = UICommand(title: "T", subtitle: "S", image: one, selectedImage: two, action: selector, propertyList: "P",
                            alternates: [], discoverabilityTitle: "D", attributes: .disabled, state: .mixed)
    check(command.title == "T" && command.subtitle == "S" && command.selectedImage?.size.width == 3, "command")
    check(command.action == selector && command.propertyList as? String == "P" && command.state == .mixed, "command state")

    let menu = UIMenu(title: "M", subtitle: "S", image: one, identifier: UIMenu.Identifier("m"), options: .displayInline,
                      preferredElementSize: .small, children: [action, command])
    check(menu.title == "M" && menu.subtitle == "S" && menu.preferredElementSize == .small, "menu")
    check(menu.children.count == 2 && menu.options == .displayInline && menu.identifier.rawValue == "m", "menu content")
    let replaced = menu.replacingChildren([action])
    check(replaced.subtitle == "S" && replaced.preferredElementSize == .small && replaced.children.count == 1, "replaced children")
    check(UIMenu().preferredElementSize == .automatic, "menu default size")

    let target = Target()
    let item = UIBarButtonItem(title: "T", image: one, target: target, action: selector, menu: menu)
    check(item.title == "T" && item.image?.size.width == 2, "bar item title and image")
    check(item.target === target && item.action == selector, "bar item action")
    check(item.menu?.title == "M", "bar item menu")

    // Traits.
    func names(_ traits: [UITrait]) -> Set<String> { return Set(traits.map { "\($0)" }) }
    let none = UITraitCollection(), dark = UITraitCollection(userInterfaceStyle: .dark)
    let more = UITraitCollection(traitsFrom: [dark, UITraitCollection(displayScale: 3), UITraitCollection(horizontalSizeClass: .compact)])
    check(names(dark.changedTraits(from: none)) == ["UITraitUserInterfaceStyle"], "one changed trait")
    check(names(none.changedTraits(from: dark)) == ["UITraitUserInterfaceStyle"], "one removed trait")
    check(names(more.changedTraits(from: dark)) == ["UITraitDisplayScale", "UITraitHorizontalSizeClass"], "two changed traits")
    check(dark.changedTraits(from: dark).isEmpty && none.changedTraits(from: nil).isEmpty, "no changed traits")
    check(names(dark.changedTraits(from: nil)) == ["UITraitUserInterfaceStyle"], "changed from nothing")
    let active = none.replacing(UITraitActiveAppearance.self, value: .active)
    check(names(active.changedTraits(from: none)) == ["UITraitActiveAppearance"], "changed active appearance")
    // The Objective-C method.
    let compare = NSSelectorFromString("changedTraitsFromTraitCollection:")
    func count(_ traits: UITraitCollection, _ other: UITraitCollection?) -> Int? {
        let changed: AnyObject = traits.perform(compare, with: other).takeUnretainedValue()
        return (changed as? NSSet).map { Array($0).count }
    }
    check(count(none, nil) == 0 && count(dark, nil) == 1 && count(more, dark) == 2, "changed traits in Objective-C")
    let custom = none.replacing(Custom.self, value: 5)
    check(names(custom.changedTraits(from: none)) == ["Custom"], "changed custom trait")
    check(custom.changedTraits(from: none.replacing(Custom.self, value: 5)).isEmpty, "same custom trait")
    let pair = none.replacing(CustomPair.self, value: Pair(value: 1))
    check(pair.changedTraits(from: none.replacing(CustomPair.self, value: Pair(value: 1))).isEmpty, "same pair trait")
    check(names(pair.changedTraits(from: none)) == ["CustomPair"], "changed pair trait")
    let opaque = none.replacing(CustomOpaque.self, value: Opaque(value: 1))
    check(opaque.changedTraits(from: opaque).isEmpty, "same collection")
    check(names(opaque.changedTraits(from: none.replacing(CustomOpaque.self, value: Opaque(value: 1)))) == ["CustomOpaque"],
          "values that cannot be compared")
    let object = Object(), holder = none.replacing(CustomObject.self, value: object)
    check(holder.changedTraits(from: none.replacing(CustomObject.self, value: object)).isEmpty, "same object")
    check(names(holder.changedTraits(from: none.replacing(CustomObject.self, value: Object()))) == ["CustomObject"], "other object")
    let color = names(UITraitCollection.systemTraitsAffectingColorAppearance)
    check(color.isSuperset(of: ["UITraitUserInterfaceIdiom", "UITraitUserInterfaceStyle", "UITraitDisplayGamut",
                                "UITraitAccessibilityContrast", "UITraitUserInterfaceLevel", "UITraitActiveAppearance"]), "color traits")
    check(color.isDisjoint(with: ["UITraitDisplayScale", "UITraitLayoutDirection", "UITraitHorizontalSizeClass"]), "other traits")

    // Scenes. There is none without an application, so the registration is only compiled.
    @MainActor func register(_ scene: UIWindowScene) {
        let one = scene.registerForTraitChanges([UITraitUserInterfaceStyle.self]) { (_: UIWindowScene, _) in }
        scene.unregisterForTraitChanges(one)
        scene.registerForTraitChanges([UITraitUserInterfaceStyle.self], target: target, action: selector)
    }
    let activity = NSUserActivity(activityType: "org.example.test")
    var request = UISceneSessionActivationRequest(userActivity: activity)
    check(request.role == .windowApplication && request.session == nil && request.userActivity === activity, "scene request")
    let same = request
    check(same == request && same.hashValue == request.hashValue && request.options == nil, "equal scene requests")
    request.userActivity = nil
    check(same != request, "changed scene request")

    // Animations call the block at once.
    let view = UIView(frame: .zero)
    var called = false
    UIView.animate(springDuration: 0.1, bounce: 0.2, initialSpringVelocity: 0, delay: 0, options: [], animations: {
        called = true
        view.alpha = 0.5
    }, completion: { _ in })
    check(called && view.alpha == 0.5, "spring animation")

    let style = NSMutableParagraphStyle()
    style.alignment = .center
    var text = AttributedString("text")
    text.uiKit.paragraphStyle = style
    let attributes = NSAttributedString(text).attributes(at: 0, effectiveRange: nil)
    check((attributes[.paragraphStyle] as? NSParagraphStyle)?.alignment == .center, "paragraph style")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
