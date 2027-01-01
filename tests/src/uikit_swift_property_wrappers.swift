// Copyright (C) 2026 Lubos Dolezel
//
// @UIView.Invalidating and @UIViewController.ViewLoading: what is invalidated, when and in which order, and when the
// view is loaded. The expectations were checked on macOS 26 (Mac Catalyst).
//
// Build: as uikit_swift_configurations.swift. Needs a display.

import Foundation
import UIKit

var failures = 0
var log: [String] = []

func check(_ expected: [String], _ line: Int = #line, _ body: () -> Void) {
    log = []
    body()
    if log != expected {
        print("FAIL line \(line): \(log), expected \(expected)")
        failures += 1
    }
}

struct Mark: UIViewInvalidating {
    let name: String
    func invalidate(view: UIView) { log.append(name + String((view as! Probe).marked)) }
}

class Probe: UIView {
    @Invalidating(.display) var display = 0
    @Invalidating(.layout) var layout = 0
    @Invalidating(.constraints) var constraint = 0
    @Invalidating(.intrinsicContentSize) var size = 0
    @Invalidating(.configuration) var configuration = 0
    @Invalidating(.properties) var property = 0
    @Invalidating(.display, .layout, .constraints, .intrinsicContentSize) var all = 0
    @Invalidating(Mark(name: "a"), Mark(name: "b"), Mark(name: "c")) var marked = 0
    @Invalidating(
        Mark(name: "a"), Mark(name: "b"), Mark(name: "c"), Mark(name: "d"), Mark(name: "e"),
        Mark(name: "f"), Mark(name: "g"), Mark(name: "h"), Mark(name: "i"), Mark(name: "j")
    ) var ten = 0
    @Invalidating(.layout) var number = Double.nan
    @Invalidating(.layout) var text: String? = nil
    override func setNeedsDisplay() { log.append("display"); super.setNeedsDisplay() }
    override func setNeedsLayout() { log.append("layout"); super.setNeedsLayout() }
    override func setNeedsUpdateConstraints() { log.append("constraints"); super.setNeedsUpdateConstraints() }
    override func invalidateIntrinsicContentSize() { log.append("size"); super.invalidateIntrinsicContentSize() }
    override func setNeedsUpdateProperties() { log.append("properties"); super.setNeedsUpdateProperties() }
}

class CollectionCell: UICollectionViewCell {
    @Invalidating(.configuration) var value = 0
    override func setNeedsUpdateConfiguration() { log.append("configuration"); super.setNeedsUpdateConfiguration() }
}

class TableCell: UITableViewCell {
    @Invalidating(.configuration) var value = 0
    override func setNeedsUpdateConfiguration() { log.append("configuration"); super.setNeedsUpdateConfiguration() }
}

class Header: UITableViewHeaderFooterView {
    @Invalidating(.configuration) var value = 0
    override func setNeedsUpdateConfiguration() { log.append("configuration"); super.setNeedsUpdateConfiguration() }
}

class Button: UIButton {
    @Invalidating(.configuration) var value = 0
    override func setNeedsUpdateConfiguration() { log.append("configuration"); super.setNeedsUpdateConfiguration() }
}

class Controller: UIViewController {
    @ViewLoading var label: UILabel
    @ViewLoading var number: Int = 7
    override func loadView() { log.append("loadView"); view = UIView() }
    override func viewDidLoad() {
        super.viewDidLoad()
        log.append("viewDidLoad")
        label = UILabel()
        label.text = "set"
    }
}

let probe = Probe(frame: CGRect(x: 0, y: 0, width: 10, height: 10))
check([]) { _ = probe.display }
check([]) { probe.display = 0 }
check(["display"]) { probe.display = 1 }
check(["display"]) { probe.display += 1 }
check(["layout"]) { probe.layout = 1 }
check(["constraints"]) { probe.constraint = 1 }
check(["size"]) { probe.size = 1 }
check(["properties"]) { probe.property = 1 }
check([]) { probe.configuration = 1 }
check(["display", "layout", "constraints", "size"]) { probe.all = 1 }
// The new value is already stored when the invalidations run.
check(["a5", "b5", "c5"]) { probe.marked = 5 }
check([]) { probe.marked = 5 }
check(["a5", "b5", "c5", "d5", "e5", "f5", "g5", "h5", "i5", "j5"]) { probe.ten = 1 }
// NaN differs from itself, so setting it always counts as a change.
check(["layout"]) { probe.number = .nan }
check([]) { probe.text = nil }
check(["layout"]) { probe.text = "a" }

let collectionCell = CollectionCell(frame: .zero)
check(["configuration"]) { collectionCell.value = 1 }
let tableCell = TableCell(style: .default, reuseIdentifier: nil)
check(["configuration"]) { tableCell.value = 1 }
let header = Header(reuseIdentifier: nil)
check(["configuration"]) { header.value = 1 }
let button = Button(frame: .zero)
check(["configuration"]) { button.value = 1 }

let read = Controller()
check(["loadView", "viewDidLoad", "set"]) { log.append(read.label.text ?? "nil") }
check([]) { _ = read.label }
let written = Controller()
check(["false"]) { written.label = UILabel(); log.append(String(written.isViewLoaded)) }
let preset = Controller()
check(["loadView", "viewDidLoad", "7"]) { log.append(String(preset.number)) }

print(failures == 0 ? "PASS" : "FAIL")
exit(failures == 0 ? 0 : 1)
