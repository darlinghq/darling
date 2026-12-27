// Copyright (C) 2026 Lubos Dolezel
//
// The Swift form of the content unavailable configuration, its state, its view and the view controller's property.
// Holds on macOS 26.7.3 (Mac Catalyst) too.
//
// Build (guest binary, against a configured build tree): swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch> and -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit), linked with
// -framework UIKit.  Creates views, so it needs a display.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

@MainActor func find<T: UIView>(_ type: T.Type, in view: UIView) -> [T] {
    return view.subviews.flatMap { ($0 as? T).map { [$0] } ?? find(type, in: $0) }
}

final class Controller: UIViewController {
    var states: [UIContentUnavailableConfigurationState] = []
    override func updateContentUnavailableConfiguration(using state: UIContentUnavailableConfigurationState) {
        states.append(state)
    }
}

MainActor.assumeIsolated {
    var empty = UIContentUnavailableConfiguration.empty()
    check(empty == .empty() && empty.text == nil && empty.image == nil && empty.button.title == nil, "empty")
    check(empty.buttonProperties.isEnabled && empty.alignment == .center, "defaults")
    check(empty.directionalLayoutMargins.top == 16 && empty.directionalLayoutMargins.leading == 32, "margins")
    check([empty.imageToTextPadding, empty.textToSecondaryTextPadding, empty.textToButtonPadding,
           empty.buttonToSecondaryButtonPadding] == [15, 3, 20, 15], "paddings")
    check(empty.imageProperties.tintColor == .secondaryLabel && empty.textProperties.font.pointSize == 22, "tint and font")
    let loading = UIContentUnavailableConfiguration.loading()
    check(loading.text != nil && loading.imageToTextPadding == 8, "loading")
    let search = UIContentUnavailableConfiguration.search()
    check(search.image != nil && search.text != nil && search != empty, "search has an image and a text")

    // A value: changing a copy leaves the original alone.
    let original = empty
    empty.text = "Nothing here"
    empty.secondaryText = "Try again"
    empty.textProperties.numberOfLines = 2
    empty.imageProperties.maximumSize = CGSize(width: 30, height: 40)
    empty.imageToTextPadding = 33
    empty.directionalLayoutMargins.top = 7
    empty.button = .filled()
    empty.button.title = "Retry"
    empty.buttonProperties.role = .cancel
    empty.button.cornerStyle = .capsule
    empty.button.background.backgroundColor = .blue
    empty.buttonProperties.primaryAction = UIAction(title: "Go") { _ in }
    empty.background.backgroundColor = .red
    empty.background.cornerRadius = 9
    empty.background.strokeWidth = 3
    check(original.text == nil && original.textProperties.numberOfLines != 2 && original != empty, "value semantics")

    // The search text of the state does not change the texts.
    var state = UIContentUnavailableConfigurationState(traitCollection: UITraitCollection(userInterfaceStyle: .dark))
    state.searchText = "zebra"
    state[UIConfigurationStateCustomKey("key")] = 5
    check(state.traitCollection.userInterfaceStyle == .dark && state[UIConfigurationStateCustomKey("key")] == AnyHashable(5), "state")
    check(search.updated(for: state) == search && empty.updated(for: state) == empty, "updated for a state")

    // Through the view, which keeps it in its Objective-C form.
    let view = UIContentUnavailableView(configuration: empty)
    let kept = view.configuration as? UIContentUnavailableConfiguration
    check(kept == empty, "nothing is lost")
    check(kept?.text == "Nothing here" && kept?.secondaryText == "Try again", "texts")
    check(kept?.textProperties.numberOfLines == 2 && kept?.imageToTextPadding == 33, "text properties and padding")
    check(kept?.imageProperties.maximumSize == CGSize(width: 30, height: 40), "image properties")
    check(kept?.directionalLayoutMargins.top == 7 && kept?.background.backgroundColor == .red, "margins and background")
    check(kept?.button.title == "Retry" && kept?.buttonProperties.role == .cancel, "button")
    check(empty.makeContentView() is UIContentUnavailableView, "content view")
    view.frame = CGRect(x: 0, y: 0, width: 400, height: 400)
    view.layoutIfNeeded()
    let shown = find(UIButton.self, in: view).first { $0.titleLabel?.text == "Retry" }
    check(shown != nil, "the button is shown")

    // From Objective-C: the button, made there, keeps its title.
    let object = (NSClassFromString("UIButtonConfiguration") as! NSObject.Type)
        .perform(NSSelectorFromString("filledButtonConfiguration")).takeUnretainedValue() as! NSObject
    object.setValue("Made there", forKey: "title")
    object.setValue(4, forKey: "cornerStyle")
    let foreign = (NSClassFromString("UIContentUnavailableConfiguration") as! NSObject.Type)
        .perform(NSSelectorFromString("loadingConfiguration")).takeUnretainedValue() as! NSObject
    foreign.setValue(object, forKey: "button")
    view.setValue(foreign, forKey: "configuration")
    let read = view.configuration as? UIContentUnavailableConfiguration
    check(read?.button.title == "Made there" && read?.button.cornerStyle == .capsule, "a button made in Objective-C")
    check(read?.text != nil && read != empty, "a configuration made in Objective-C")

    // Changes made in Objective-C to an object that came from Swift.
    view.configuration = empty
    let bridged = view.value(forKey: "configuration") as! NSObject
    let bridgedButton = (bridged.value(forKey: "button") as! NSObject).copy() as! NSObject
    bridgedButton.setValue("Changed button", forKey: "title")
    bridged.setValue("Changed", forKey: "text")
    bridged.setValue(bridgedButton, forKey: "button")
    view.setValue(bridged, forKey: "configuration")
    let changed = view.configuration as? UIContentUnavailableConfiguration
    check(changed?.text == "Changed" && changed?.button.title == "Changed button", "changes made in Objective-C")

    // The style's fill follows the state, also when an updated configuration is updated again.
    // The application's own color stays.
    let button = UIButton(type: .system)
    func updated(_ configuration: NSObject) -> NSObject {
        return configuration.perform(NSSelectorFromString("updatedConfigurationForButton:"), with: button)
            .takeUnretainedValue() as! NSObject
    }
    func fill(_ configuration: NSObject) -> UIColor? {
        return configuration.value(forKeyPath: "background.backgroundColor") as? UIColor
    }
    let enabled = updated(object)
    button.isEnabled = false
    let disabled = updated(enabled)
    check(fill(enabled) != nil && fill(disabled) != fill(enabled), "disabled fill")
    button.isEnabled = true
    check(fill(updated(disabled)) == fill(enabled), "enabled fill again")
    object.setValue(UIColor.blue, forKeyPath: "background.backgroundColor")
    check(fill(updated(object)) == .blue, "own fill")

    let actions = ["a", "a", "b"].map { UIAction(title: "", identifier: UIAction.Identifier($0)) { _ in } }
    check(actions[0] == actions[1] && actions[0] != actions[2], "actions compare by identifier")
    var stripped = loading
    stripped.text = nil
    stripped.textProperties = original.textProperties
    stripped.imageProperties = original.imageProperties
    stripped.imageToTextPadding = original.imageToTextPadding
    check(stripped != original, "loading is not empty")

    // Through the view controller, also for another kind of configuration.
    let controller = Controller()
    check(controller.contentUnavailableConfiguration == nil, "none at first")
    controller.contentUnavailableConfiguration = empty
    let set = controller.contentUnavailableConfiguration as? UIContentUnavailableConfiguration
    check(set?.text == "Nothing here" && set?.button.title == "Retry", "view controller")
    var list = UIListContentConfiguration.cell()
    list.text = "A list"
    controller.contentUnavailableConfiguration = list
    check((controller.contentUnavailableConfiguration as? UIListContentConfiguration)?.text == "A list", "list configuration")
    controller.contentUnavailableConfiguration = nil
    check(controller.contentUnavailableConfiguration == nil, "none again")
    check(controller.contentUnavailableConfigurationState.searchText == nil, "the view controller has a state")
    controller.setNeedsUpdateContentUnavailableConfiguration()
    controller.view.layoutIfNeeded()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.2))
    check(!controller.states.isEmpty, "the update method is called")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
