// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The document, the editor and the toolbar of the Mac Catalyst PaperKit. It passes with the framework of macOS 26.7.3 too.

import CoreGraphics
import Foundation
import PaperKit
import PencilKit
import UIKit

// Darling's CoreGraphics has no Swift initializer for it.
@_silgen_name("CGBitmapContextCreate")
func bitmapContext(_ data: UnsafeMutableRawPointer?, _ width: Int, _ height: Int, _ bits: Int, _ bytesPerRow: Int, _ space: CGColorSpace, _ info: UInt32) -> CGContext?

var failures = 0
@MainActor func check(_ condition: Bool, _ what: String) {
	print(condition ? "ok:" : "FAIL:", what)
	if !condition { failures += 1 }
}
setvbuf(stdout, nil, _IONBF, 0)

func line(_ x: CGFloat, _ y: CGFloat) -> PKDrawing {
	let points = [0, 1, 2, 3].map { (i: CGFloat) -> PKStrokePoint in
		PKStrokePoint(location: CGPoint(x: x + i * 100 / 3, y: y), timeOffset: Double(i) * 0.1, size: CGSize(width: 10, height: 10), opacity: 1, force: 1, azimuth: 0, altitude: 1)
	}
	return PKDrawing(strokes: [PKStroke(ink: PKInk(.pen, color: .red), path: PKStrokePath(controlPoints: points, creationDate: Date(timeIntervalSinceReferenceDate: 0)))])
}

@MainActor final class Watcher: NSObject, @MainActor PaperMarkupViewController.Delegate {
	var markups = 0, selections = 0, frames: [CGRect] = []
	func paperMarkupViewControllerDidChangeMarkup(_ controller: PaperMarkupViewController) { markups += 1 }
	func paperMarkupViewControllerDidChangeSelection(_ controller: PaperMarkupViewController) { selections += 1 }
	func paperMarkupViewControllerDidBeginDrawing(_ controller: PaperMarkupViewController) {}
	func paperMarkupViewControllerDidChangeContentVisibleFrame(_ controller: PaperMarkupViewController) { frames.append(controller.contentVisibleFrame) }
}

let page = CGRect(x: 0, y: 0, width: 300, height: 200)

@MainActor func document() async throws {
	let drawing = line(50, 50), empty = PaperMarkup(bounds: page)
	var a = empty
	check(a == empty && a != PaperMarkup(bounds: page), "only a copy is equal")
	check(a.contentsRenderFrame.isNull, "no content, no frame")
	a.append(contentsOf: drawing)
	check(a != empty && a.contentsRenderFrame == drawing.bounds && a.bounds == page, "a drawing in a document")
	var b = a
	b.bounds = b.bounds
	check(a != b, "any change makes a document different")
	b.append(contentsOf: PaperMarkup(bounds: .null))
	b.transformContent(CGAffineTransform(translationX: 400, y: 0))
	check(abs(b.contentsRenderFrame.minX - a.contentsRenderFrame.minX - 400) < 0.01 && b.bounds == page, "the content moves, not the page")
	let moved = b.contentsRenderFrame
	b.append(contentsOf: a)
	check(b.contentsRenderFrame == moved, "content of a copy is not added again")
	var c = a
	c.append(contentsOf: b)
	check(c.contentsRenderFrame == moved, "the moved one wins")
	var other = PaperMarkup(bounds: page)
	other.append(contentsOf: drawing)
	b.append(contentsOf: other)
	check(b.contentsRenderFrame == moved.union(a.contentsRenderFrame), "one document in another")
	let back = try PaperMarkup(dataRepresentation: await b.dataRepresentation())
	check(back == b && back.contentsRenderFrame == b.contentsRenderFrame && back.bounds == page, "a document survives its data")
	do { _ = try PaperMarkup(dataRepresentation: Data([1, 2, 3])); check(false, "wrong data must throw") } catch { check(true, "wrong data throws") }
	var twice = a
	twice.append(contentsOf: drawing)
	twice.transformContent(CGAffineTransform(translationX: 0, y: 40))
	let both = try PaperMarkup(dataRepresentation: await twice.dataRepresentation())
	check(both == twice && both.contentsRenderFrame == twice.contentsRenderFrame, "the same drawing twice survives too")
	let text = await a.indexableContent
	let none = await empty.indexableContent
	check(text == "\n" && none == "", "a drawing has no text but a line break")

	let red = await pixels(a)
	check(red.at(100, 50)[0] > 200 && red.at(100, 50)[1] < 80 && red.at(100, 50)[3] > 200, "a red line at its own place")
	check(red.at(100, 100)[3] == 0 && red.at(20, 50)[3] == 0, "nothing beside it")

	// Darling's own data, damaged. The format of macOS is another one.
	if var saved = try? PropertyListSerialization.propertyList(from: await a.dataRepresentation(), format: nil) as? [String: Any],
		saved["DarlingPaperVersion"] != nil, let items = saved["drawings"] as? [Any] {
		func refused(_ key: String, _ value: Any) -> Bool {
			var damaged = saved
			damaged[key] = value
			guard let data = try? PropertyListSerialization.data(fromPropertyList: damaged, format: .binary, options: 0) else { return false }
			return (try? PaperMarkup(dataRepresentation: data)) == nil
		}
		check(refused("drawings", items + items) && refused("drawings", [1]), "own data: the same item twice, and no item")
		check(refused("document", "x") && refused("version", 1), "own data: wrong identities")
		check(refused("bounds", [-Double.infinity, 0, Double.infinity, 0]) && refused("bounds", [Double.nan, 0, 1, 1]) && refused("bounds", [0.0, 0.0]), "own data: wrong bounds")
		saved["bounds"] = [Double.infinity, Double.infinity, 0, 0]
		check(!refused("version", saved["version"]!), "own data: no bounds are fine")
	}
}

struct Pixels {
	let bytes: [UInt8]
	func at(_ x: Int, _ y: Int) -> [UInt8] { Array(bytes[((199 - y) * 1200 + x * 4)..<((199 - y) * 1200 + x * 4 + 4)]) } // y up
	func height(_ x: Int) -> Int { (0..<200).filter { at(x, $0)[3] > 100 }.count }
	/// The rows with ink anywhere in the middle of the line, so that gaps in a texture do not count.
	var extent: Int { (0..<200).filter { y in (100..<200).contains { at($0, y)[3] > 100 } }.count }
	func columns(_ y: Int) -> [Int] { (0..<300).filter { at($0, y)[3] > 100 } }
}

@MainActor func pixels(_ markup: PaperMarkup, dark: Bool = false, rightToLeft: Bool = false) async -> Pixels {
	let memory = UnsafeMutableRawPointer.allocate(byteCount: 240000, alignment: 16)
	memory.initializeMemory(as: UInt8.self, repeating: 0, count: 240000)
	defer { memory.deallocate() }
	let context = bitmapContext(memory, 300, 200, 8, 1200, CGColorSpaceCreateDeviceRGB(), CGImageAlphaInfo.premultipliedLast.rawValue)!
	await markup.draw(in: context, frame: CGRect(x: 0, y: 0, width: 30, height: 20), options: RenderingOptions(darkUserInterfaceStyle: dark, layoutRightToLeft: rightToLeft))
	return Pixels(bytes: [UInt8](UnsafeRawBufferPointer(start: memory, count: 240000)))
}

@MainActor func inks() async {
	func document(_ ink: PKInkingTool.InkType, _ color: UIColor, _ sizes: [CGFloat], mask: UIBezierPath? = nil) -> PaperMarkup {
		let points = sizes.enumerated().map { (i, size) in
			PKStrokePoint(location: CGPoint(x: 50 + i * 50, y: 100), timeOffset: Double(i) * 0.1, size: CGSize(width: size, height: size), opacity: 1, force: 1, azimuth: 0, altitude: 1)
		}
		var markup = PaperMarkup(bounds: page)
		markup.append(contentsOf: PKDrawing(strokes: [PKStroke(ink: PKInk(ink, color: color), path: PKStrokePath(controlPoints: points, creationDate: Date()), mask: mask)]))
		return markup
	}
	let even = [CGFloat](repeating: 10, count: 5)
	let black = document(.pen, .black, even), white = document(.pen, .white, even), red = document(.pen, .red, even)
	let blackInDark = await pixels(black, dark: true), whiteInDark = await pixels(white, dark: true), redInDark = await pixels(red, dark: true)
	check(blackInDark.at(150, 100) == [255, 255, 255, 255] && whiteInDark.at(150, 100) == [0, 0, 0, 255], "black and white change places in the dark style")
	check(redInDark.at(150, 100) == [255, 0, 0, 255], "red stays")
	func close(_ a: [UInt8], _ b: [Int]) -> Bool { zip(a, b).allSatisfy { abs(Int($0) - $1) <= 2 } }
	let brown = await pixels(document(.pen, UIColor(red: 0.6, green: 0.4, blue: 0.2, alpha: 1), even), dark: true)
	check(close(brown.at(150, 100), [204, 153, 102, 255]), "brown gets the opposite lightness")
	UITraitCollection.current = UITraitCollection(userInterfaceStyle: .light)
	let label = document(.pen, .label, even)
	UITraitCollection.current = UITraitCollection(userInterfaceStyle: .dark)
	let labelInLight = await pixels(label), labelInDark = await pixels(label, dark: true)
	UITraitCollection.current = UITraitCollection(userInterfaceStyle: .light)
	check(labelInLight.at(150, 100)[0] == 0 && labelInLight.at(150, 100)[3] > 200 && labelInDark.at(150, 100)[0] > 200, "a system color keeps the style of its ink")
	let thin = await pixels(document(.pen, .red, [1.5, 1.5, 1.5, 1.5])), thinner = (90..<111).filter { thin.at(150, $0)[3] > 0 }
	check(thinner.isEmpty, "a pen that is too thin draws nothing")
	let mirrored = await pixels(black, rightToLeft: true)
	check(mirrored.at(150, 100) == [0, 0, 0, 255], "the direction of the layout changes nothing")
	// Heights of a line of size 10 on macOS.
	for (name, ink, height) in [("pen", .pen, 16), ("pencil", .pencil, 20), ("marker", .marker, 5), ("monoline", .monoline, 16), ("fountain pen", .fountainPen, 4),
		("watercolor", .watercolor, 18), ("crayon", .crayon, 19), ("reed", .reed, 2)] as [(String, PKInkingTool.InkType, Int)] {
		let found = await pixels(document(ink, .red, even)).extent
		check(abs(found - height) <= 2, "a line of the \(name) has its height (\(found))")
	}
	let growing = await pixels(document(.pen, .red, [4, 8, 12, 16, 20]))
	check(abs(growing.height(100) - 12) <= 2 && abs(growing.height(200) - 28) <= 2, "a line gets wider with its points")
	let one = await pixels(document(.pen, .red, [10])).columns(100)
	check(abs(one.count - 16) <= 2, "one point is a dot")
	var masked = document(.pen, .red, even, mask: UIBezierPath(rect: CGRect(x: 100, y: 0, width: 50, height: 200)))
	masked.transformContent(CGAffineTransform(translationX: 40, y: 0))
	let part = await pixels(masked).columns(100)
	check(part.first == 140 && part.last == 189, "the mask moves with its stroke")
}

/// macOS lays out new content a little later.
@MainActor func settle(_ editor: PaperMarkupViewController) async {
	editor.view.layoutIfNeeded()
	try? await Task.sleep(nanoseconds: 300_000_000)
}

@MainActor func controllers() async {
	let drawing = line(50, 50)
	var a = PaperMarkup(bounds: page)
	a.append(contentsOf: drawing)
	check(PaperMarkupViewController(markup: nil, supportedFeatureSet: .latest).markup == nil, "an editor without a document")
	let editor = PaperMarkupViewController(markup: a, supportedFeatureSet: .latest), watcher = Watcher()
	check(!editor.isViewLoaded && editor.markup == a && editor.isEditable && editor.contentView == nil, "a new editor")
	check(editor.directTouchMode == .selection && editor.zoomRange == 1...1, "its touch mode and zoom")
	editor.delegate = watcher
	editor.view.frame = CGRect(x: 0, y: 0, width: 600, height: 400)
	editor.view.layoutIfNeeded()
	check(editor.contentVisibleFrame == CGRect(x: -150, y: -100, width: 600, height: 400), "the page is in the middle")
	check(watcher.frames.last == editor.contentVisibleFrame && watcher.markups == 0, "the delegate hears of the frame")
	// macOS may call a second time when the change makes it lay out the page.
	editor.markup = PaperMarkup(bounds: page)
	let first = watcher.markups
	editor.markup?.append(contentsOf: drawing)
	check(first >= 1 && watcher.markups > first && editor.markup != a, "and of every new document")
	editor.zoomRange = 0.5...4
	editor.setContentVisibleFrame(CGRect(x: 0, y: 0, width: 150, height: 100), animated: false)
	check(editor.contentVisibleFrame == CGRect(x: 0, y: 0, width: 150, height: 100), "a part of the page")
	let behind = UIView(frame: page)
	editor.contentView = behind
	check(editor.contentView === behind && behind.superview != nil && behind.frame == page, "a view behind the document")
	let before = watcher.markups
	editor.markup = nil
	check(editor.markup == nil && watcher.markups > before, "the document can go away")

	editor.markup = PaperMarkup(bounds: page)
	func shown(_ x: CGFloat, _ y: CGFloat, _ width: CGFloat, _ height: CGFloat) -> CGRect {
		editor.setContentVisibleFrame(CGRect(x: x, y: y, width: width, height: height), animated: false)
		return editor.contentVisibleFrame
	}
	check(shown(0, 0, 150, 200) == page && shown(0, 0, 300, 100) == page, "another shape fits in the view, on the page")
	check(shown(100, 50, 10, 10) == CGRect(x: 30, y: 5, width: 150, height: 100), "the largest zoom")
	check(shown(0, 0, 9000, 9000) == CGRect(x: -450, y: -300, width: 1200, height: 800), "the smallest zoom")
	check(shown(1000, 1000, 150, 100) == CGRect(x: 150, y: 100, width: 150, height: 100), "a place beside the page")
	check(shown(0, 0, 0, 0) == CGRect(x: 0, y: 0, width: 150, height: 100), "an empty rectangle")
	check(shown(1000, 1000, 150, 100).minX == 150, "beside the page again")
	editor.view.frame.size = CGSize(width: 300, height: 200)
	await settle(editor)
	check(editor.contentVisibleFrame == CGRect(x: 150, y: 100, width: 75, height: 50), "a smaller view keeps corner and zoom")
	editor.view.frame.size = CGSize(width: 600, height: 400)
	for (bounds, expected) in [(page, CGRect(x: -150, y: -100, width: 600, height: 400)), (CGRect(x: 50, y: 70, width: 2000, height: 1000), CGRect(x: 0, y: 0, width: 600, height: 400))] {
		_ = shown(100, 50, 10, 10)
		editor.markup = PaperMarkup(bounds: bounds)
		await settle(editor)
		check(editor.contentVisibleFrame == expected, "a new document of \(bounds.width) starts at its corner with zoom 1")
	}
	let part = CGRect(x: 100, y: 60, width: 150, height: 100)
	func keeps(_ change: (inout PaperMarkup) -> Void) async -> Bool {
		editor.markup = a
		await settle(editor)
		_ = shown(100, 60, 150, 100)
		var copy = editor.markup!
		change(&copy)
		editor.markup = copy
		await settle(editor)
		return editor.contentVisibleFrame == part
	}
	let edited = await keeps { $0.append(contentsOf: drawing) }, larger = await keeps { $0.bounds = CGRect(x: 0, y: 0, width: 500, height: 400) }
	check(edited && larger, "a change of the document keeps corner and zoom")
	let other = await keeps { $0 = PaperMarkup(bounds: page) }
	check(!other, "another document does not")
	editor.markup = a
	await settle(editor)
	if let data = try? await editor.markup!.dataRepresentation(), let back = try? PaperMarkup(dataRepresentation: data) {
		_ = shown(100, 60, 150, 100)
		editor.markup = back
		await settle(editor)
		check(editor.contentVisibleFrame == part, "the document read from its data keeps them")
	} else { check(false, "saving the document") }
	var unknown = PaperMarkup(bounds: page)
	unknown.append(contentsOf: drawing)
	editor.selectedMarkup = PaperMarkup(bounds: page)
	await settle(editor)
	check(watcher.selections == 0, "selecting nothing again is not reported")
	editor.selectedMarkup = unknown
	await settle(editor)
	check(editor.selectedMarkup.contentsRenderFrame.isNull && watcher.selections == 1, "what is not in the document cannot be selected, but is reported")
	editor.selectedMarkup = PaperMarkup(bounds: page)
	await settle(editor)
	check(watcher.selections == 2, "and so is the end of it")
	editor.markup = nil
	editor.view.setNeedsLayout() // macOS shows this only after a layout.
	await settle(editor)
	check(editor.contentVisibleFrame == CGRect(x: 0, y: 0, width: 600, height: 400), "without a document too")
	editor.markup = PaperMarkup(bounds: page)
	await settle(editor)
	check(editor.selectedMarkup.bounds == page && editor.selectedMarkup.contentsRenderFrame.isNull, "nothing is selected")
	let early = PaperMarkupViewController(markup: a, supportedFeatureSet: .latest)
	early.zoomRange = 0.5...4
	early.setContentVisibleFrame(CGRect(x: 0, y: 0, width: 150, height: 100), animated: false)
	early.view.frame = CGRect(x: 0, y: 0, width: 600, height: 400)
	early.view.layoutIfNeeded()
	check(early.contentVisibleFrame == CGRect(x: -150, y: -100, width: 600, height: 400), "too early for a part of the page")

	let toolbar = MarkupToolbarViewController(supportedFeatureSet: .latest)
	check(toolbar.selectedIndirectPointerTouchMode == .selection && toolbar.delegate == nil, "a new toolbar")
	toolbar.delegate = editor as? any MarkupToolbarViewController.Delegate
	check(toolbar.delegate != nil && FeatureSet.latest == FeatureSet.latest, "the editor can be the delegate of the toolbar")
}

do { try await document() } catch { check(false, "document: \(error)") }
await inks()
await controllers()
print(failures == 0 ? "PASS: paperkit_markup" : "FAIL: \(failures) checks")
exit(failures == 0 ? 0 : 1)
