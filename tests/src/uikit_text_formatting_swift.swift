// Copyright (C) 2026 Lubos Dolezel
//
// The Swift names of the text formatting controller, its components and UIBarButtonItemGroup.fixedGroup that
// applications link.
// Build as a Mac Catalyst program against Darling's SDK, linking UIKit and Foundation, and run it in Darling.
// Checked on Apple's UIKit: the descriptor values with an Objective-C program on Mac Catalyst, the bar button group with a
// separate Swift program. Setters and change values were run only against Darling's code.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String) {
    if !condition {
        print("FAIL \(what)")
        failures += 1
    }
}

typealias Descriptor = UITextFormattingViewController.FormattingDescriptor

MainActor.assumeIsolated {
    check(!Descriptor(attributes: [:]).strikethroughPresent, "no attributes")
    check(Descriptor(attributes: [.strikethroughStyle: 1]).strikethroughPresent, "struck attributes")
    check(!Descriptor(attributes: [.strikethroughStyle: 0]).strikethroughPresent, "style zero")

    let text = NSMutableAttributedString(string: "abcdef")
    text.addAttribute(.strikethroughStyle, value: 1, range: NSRange(location: 2, length: 2))
    func struck(_ location: Int, _ length: Int) -> Bool {
        return Descriptor(string: text, range: NSRange(location: location, length: length)).strikethroughPresent
    }
    check(struck(2, 4), "range starting struck")
    check(!struck(0, 6), "range starting plain")
    check(struck(3, 0), "empty range in struck text")
    check(!struck(4, 2), "plain range")

    var descriptor = Descriptor(attributes: [:])
    descriptor.strikethroughPresent = true
    check(descriptor.strikethroughPresent, "setter")

    let changes: [UITextFormattingViewController.ChangeValue] = [
        .bold(true), .italic(false), .underline(true), .strikethrough(false), .textList(nil), .textColor(.red)]
    var seen = ""
    for change in changes {
        switch change {
        case .bold(true): seen += "b"
        case .italic(false): seen += "i"
        case .underline(true): seen += "u"
        case .strikethrough(false): seen += "s"
        case .textList(nil): seen += "l"
        case .textColor(let color) where color == .red: seen += "c"
        default: seen += "?"
        }
    }
    check(seen == "biuslc", "change values \(seen)")

    let item = UIBarButtonItem(title: "a", style: .plain, target: nil, action: nil)
    let representative = UIBarButtonItem(title: "b", style: .plain, target: nil, action: nil)
    let group = UIBarButtonItemGroup.fixedGroup(representativeItem: representative, items: [item])
    check(group.barButtonItems.count == 1 && group.barButtonItems.first === item, "group items")
    check(group.representativeItem === representative, "representative item")
    check(item.buttonGroup === group, "button group of the item")
    check(UIBarButtonItemGroup.fixedGroup(items: [item]).representativeItem == nil, "default representative item")

#if !APPLE
    // Apple raises here.
    check(!struck(6, 0), "range at the end")

    let key = UITextFormattingViewControllerComponentKey(rawValue: "key")
    let component = UITextFormattingViewControllerComponent.component(key, .small)
    check(component.componentKey == key && component.preferredSize == .small, "component")
    let components = UITextFormattingViewControllerComponentGroup.group([component]).components
    check(components.count == 1 && components.first == component, "component group")
    check(descriptor._bridgeToObjectiveC().strikethroughPresent, "bridged descriptor")
    check(UIButton.Configuration._clearGlass() == UIButton.Configuration.clearGlass(), "private clear glass")
#endif
}

if failures == 0 {
    print("PASS")
}
exit(failures == 0 ? 0 : 1)
