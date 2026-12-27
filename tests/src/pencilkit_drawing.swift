// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The drawing model of PencilKit, through its Swift value types.

import PencilKit
// The Mac Catalyst PencilKit has UIKit's colors and paths. The one of macOS needs an application bundle with an identifier.
#if PENCILKIT_UIKIT
import UIKit
typealias Color = UIColor
typealias Path = UIBezierPath
extension UIBezierPath {
	func line(to point: CGPoint) { addLine(to: point) }
}
func components(_ color: UIColor) -> [CGFloat] {
	var red: CGFloat = 0, green: CGFloat = 0, blue: CGFloat = 0, alpha: CGFloat = 0
	return color.getRed(&red, green: &green, blue: &blue, alpha: &alpha) ? [red, green, blue, alpha] : []
}
#else
import AppKit
typealias Color = NSColor
typealias Path = NSBezierPath
func components(_ color: NSColor) -> [CGFloat] {
	color.usingColorSpace(.sRGB).map { [$0.redComponent, $0.greenComponent, $0.blueComponent, $0.alphaComponent] } ?? []
}
#endif

var failures = 0
func check(_ condition: Bool, _ what: String) {
	print(condition ? "ok:" : "FAIL:", what)
	if !condition { failures += 1 }
}
setvbuf(stdout, nil, _IONBF, 0)

func point(_ x: CGFloat, _ y: CGFloat, _ time: Double, force: CGFloat = 1) -> PKStrokePoint {
	PKStrokePoint(location: CGPoint(x: x, y: y), timeOffset: time, size: CGSize(width: 4, height: 4), opacity: 1, force: force, azimuth: 0, altitude: 1)
}

let path = PKStrokePath(controlPoints: [point(0, 0, 0), point(30, 0, 0.1), point(60, 0, 0.2), point(90, 0, 0.3)], creationDate: Date(timeIntervalSinceReferenceDate: 1000))
let middle = path.interpolatedPoint(at: 1.5)
check(abs(middle.location.x - 45) < 0.01 && abs(middle.timeOffset - 0.15) < 0.001, "the middle of an even line")
check(abs(path.parametricValue(1, offsetBy: .distance(15)) - 1.5) < 0.01, "an offset by distance")
check(abs(path.parametricValue(1, offsetBy: .time(0.05)) - 1.5) < 0.01, "an offset by time")

let ink = PKInk(.pen, color: .red)
let stroke = PKStroke(ink: ink, path: path)
check(stroke.renderBounds.minX <= 0.01 && stroke.renderBounds.maxX >= 89.99, "a stroke covers its points")

var drawing = PKDrawing(strokes: [stroke])
let before = drawing.bounds, original = drawing
drawing.transform(using: CGAffineTransform(translationX: 100, y: 0))
check(abs(drawing.bounds.minX - before.minX - 100) < 0.01, "a transform moves the drawing")
check(original.bounds == before, "a copy keeps its place")

do {
	let back = try PKDrawing(data: drawing.dataRepresentation())
	check(back.strokes.count == 1 && back.bounds == drawing.bounds, "a drawing survives its data")
	let read = back.strokes[0]
	check(read.ink.inkType == .pen && read.path.count == 4 && read.path.creationDate == path.creationDate, "ink, points and date survive too")
} catch { check(false, "reading the data failed: \(error)") }
do { _ = try PKDrawing(data: Data([1, 2, 3])); check(false, "wrong data must throw") } catch { check(true, "wrong data throws") }
check(PKInkingTool.InkType(rawValue: "com.apple.ink.marker") == .marker && PKInkingTool.InkType(rawValue: "x") == nil, "ink types by name")

#if PENCILKIT_UIKIT
UITraitCollection.current = UITraitCollection(userInterfaceStyle: .dark)
let darkInk = PKInk(.pen, color: .label)
UITraitCollection.current = UITraitCollection(userInterfaceStyle: .light)
let lightInk = PKInk(.pen, color: .label)
check((components(darkInk.color).first ?? 0) > 0.9 && components(lightInk.color).first == 0, "an ink keeps the style in which it was made")
#endif

// Values measured on macOS 26.7.3.
func near(_ a: CGFloat, _ b: CGFloat, _ by: CGFloat = 0.001) -> Bool { abs(a - b) <= by }
let curve = PKStrokePath(controlPoints: [point(0, 0, 0), point(10, 30, 0.1), point(40, 0, 0.2)], creationDate: Date())
check(near(curve.parametricValue(0, offsetBy: .distance(5)), 0.1931), "a distance is spread evenly over a segment")
let on = curve.interpolatedPoint(at: 0.5).location
check(near(on.x, 5.4167) && near(on.y, 13.75), "a curve that is not straight")
let odd = PKStrokePoint(location: .zero, timeOffset: 0, size: .zero, opacity: 3, force: -1, azimuth: 6.2, altitude: 3)
let walk = curve.interpolatedPoints(by: .distance(20)).map(\.location)
check(walk.count == 5 && near(walk[1].x, 9.2603) && near(walk[1].y, 18.564) && near(walk[4].x, 40), "a walk by distance, with the end")
check(near(odd.opacity, 2) && odd.force == 0 && near(odd.azimuth, 6.2 - 2 * .pi) && near(odd.altitude, .pi / 2), "limits of a point")
check(near(point(0, 0, 0, force: 100).force, 65.535), "the largest force")
func walked(_ range: ClosedRange<CGFloat>? = nil, _ stride: PKStrokePath.InterpolatedSlice.Stride) -> [Double] {
	path.interpolatedPoints(in: range, by: stride).map { ($0.location.x / 30 * 100).rounded() / 100 }
}
check(walked(nil, .parametricStep(0.8)) == [0, 0.8, 1.6, 2.4, 3], "a walk by steps, with the end of the path")
check(walked(nil, .time(0.07)) == [0, 0.7, 1.4, 2.1, 2.8, 3], "a walk by time, with the end of the path")
check(walked(0.5...2, .parametricStep(0.4)) == [0.5, 0.9, 1.3, 1.7], "a walk in a range, without its end")
let bent = PKStrokePath(controlPoints: [point(10, 10, 0), point(40, 20, 0.1), point(80, 10, 0.2), point(120, 50, 0.3)], creationDate: Date())
let masked = PKStroke(ink: ink, path: bent, transform: CGAffineTransform(scaleX: 2, y: 2), mask: Path(rect: CGRect(x: 0, y: 0, width: 80, height: 80)))
check(masked.renderBounds == CGRect(x: 0, y: 0, width: 160, height: 160), "a mask gives the bounds")
check(masked.maskedPathRanges.count == 1 && near(masked.maskedPathRanges[0].lowerBound, 0) && near(masked.maskedPathRanges[0].upperBound, 0.9517, 0.04), "the part inside a mask")
for (type, box) in [(PKInkingTool.InkType.pen, CGRect(x: 5, y: 5, width: 120, height: 50)), (.marker, CGRect(x: 5, y: 6, width: 120, height: 48)),
	(.fountainPen, CGRect(x: 5, y: 7, width: 120, height: 46)), (.crayon, CGRect(x: 1, y: 1, width: 128, height: 58))] {
	let places: [(CGFloat, CGFloat)] = [(10, 10), (40, 20), (80, 10), (120, 50)]
	let points = places.map { PKStrokePoint(location: CGPoint(x: $0.0, y: $0.1), timeOffset: 0, size: CGSize(width: 6, height: 6), opacity: 1, force: 1, azimuth: 0.5, altitude: 1) }
	let s = PKStroke(ink: PKInk(type, color: .black), path: PKStrokePath(controlPoints: points, creationDate: Date()))
	check(s.renderBounds == box, "the bounds of \(type.rawValue)")
}
let wide = PKStrokePath(controlPoints: [0, 90].map { PKStrokePoint(location: CGPoint(x: $0, y: 0), timeOffset: 0, size: CGSize(width: 20, height: 10), opacity: 1, force: 1, azimuth: 0, altitude: 1) }, creationDate: Date())
check(PKStroke(ink: ink, path: wide).renderBounds == CGRect(x: -9, y: -19, width: 108, height: 38), "the height of a point reaches along x")
let turned = PKStroke(ink: ink, path: path, transform: CGAffineTransform(rotationAngle: .pi / 6))
check(turned.renderBounds == CGRect(x: -4, y: -4, width: 85, height: 53), "the bounds of a turned stroke")
if #available(macOS 26.0, *) {
	let reed = PKInkingTool.InkType.reed
	check(reed.rawValue == "com.apple.ink.reedcalligraphy" && reed.defaultWidth == 29 && reed.validWidthRange == 5...40, "the reed")
	let tilted = PKStrokePath(controlPoints: [0, 90].map { PKStrokePoint(location: CGPoint(x: $0, y: 0), timeOffset: 0, size: CGSize(width: 20, height: 12), opacity: 1, force: 1, azimuth: 0.5, altitude: 1) }, creationDate: Date())
	let s = PKStroke(ink: PKInk(reed, color: .black), path: tilted, transform: CGAffineTransform(scaleX: 10, y: 10)).renderBounds
	check(s == CGRect(x: -117, y: -79, width: 1134, height: 158), "the reed is a flat tip")
}
var changed = stroke
changed.ink.color = .blue
changed.transform = CGAffineTransform(translationX: 5, y: 0)
check(changed.ink.color == .blue && changed.ink.inkType == .pen && changed.renderBounds.minX == stroke.renderBounds.minX + 5 && stroke.transform == .identity, "a stroke can be changed, its copy stays")
check(PKDrawing().bounds.isNull, "an empty drawing has no bounds")
let copied = original
check(copied == original, "a copy is equal")
check(PKDrawing(strokes: [stroke]) != original && PKDrawing() != PKDrawing(), "the same strokes in another drawing are not")
check(original.transformed(using: .identity) != original, "a transform gives another drawing, even if nothing moves")
check(original.appending(PKDrawing()) == original && PKDrawing().appending(original) != original, "adding nothing gives the same drawing")
if let read = try? PKDrawing(data: original.dataRepresentation()) { check(read == original, "a drawing read from its data is equal") } else { check(false, "the data cannot be read") }


// A mask and a color survive the data.
let oval = Path(ovalIn: CGRect(x: 10, y: -10, width: 40, height: 20))
let cut = PKStroke(ink: PKInk(.marker, color: Color(red: 0.1, green: 0.2, blue: 0.3, alpha: 0.4)), path: path, mask: oval)
if let read = try? PKDrawing(data: PKDrawing(strokes: [cut]).dataRepresentation()).strokes.first {
	check(read.mask != nil && read.renderBounds == cut.renderBounds, "a mask survives the data")
	check(zip(components(read.ink.color), [0.1, 0.2, 0.3, 0.4]).filter { near($0, $1, 0.01) }.count == 4, "a color survives the data")
} else { check(false, "a masked stroke cannot be read") }

let vast = PKStroke(ink: ink, path: PKStrokePath(controlPoints: [point(0, 0, 1e300), point(.infinity, 0, .nan)], creationDate: Date()))
check((try? PKDrawing(data: PKDrawing(strokes: [vast]).dataRepresentation()))?.strokes.count == 1, "a drawing with useless numbers can be read back")

// Masks that the saved form cannot hold as they are.
func reread(_ mask: Path) -> PKStroke? {
	try? PKDrawing(data: PKDrawing(strokes: [PKStroke(ink: ink, path: path, mask: mask)]).dataRepresentation()).strokes.first
}
let detailed = Path()
detailed.move(to: .zero)
for i in 1...20000 { detailed.line(to: CGPoint(x: i % 100, y: i % 50)) }
let far = Path(rect: CGRect(x: 0, y: 0, width: 1e8, height: 10))
check(reread(detailed)?.renderBounds == CGRect(x: 0, y: 0, width: 99, height: 49), "a drawing with a very detailed mask can be read back")
check(reread(far) != nil, "a drawing with a very large mask can be read back")

// Damaged data. Only where the data is Darling's own format, a property list: the format of macOS is not documented.
if let plist = try? PropertyListSerialization.propertyList(from: PKDrawing(strokes: [cut]).dataRepresentation(), format: nil) as? [String: Any],
	let saved = (plist["strokes"] as? [[String: Any]])?.first {
	let damage: [(String, Any)] = [("transform", [1, 0, 0, 1, 0]), ("transform", [1, 0, 0, 1, 0, Double.nan]), ("points", [1, 2, 3]),
		("points", [Double](repeating: 1e300, count: 9)), ("points", "none"), ("color", [1, 1, 1]), ("ink", 5), ("date", 5),
		("mask", [Int]()), ("mask", [0, 1, 5, 5]), ("mask", [0, 0, 5]), ("mask", [0, 9]), ("mask", [0, 0, 1e7, 0])]
	for (key, value) in damage {
		var stroke = saved, whole = plist
		stroke[key] = value
		whole["strokes"] = [stroke]
		let data = try! PropertyListSerialization.data(fromPropertyList: whole, format: .binary, options: 0)
		check((try? PKDrawing(data: data)) == nil, "damaged data is refused: \(key) \(value)")
	}
	check(Array(path.interpolatedPoints(by: .time(0)).prefix(5)).count == 1 && Array(path.interpolatedPoints(by: .parametricStep(-1)).prefix(5)).count == 1, "a walk without progress ends")
}

print(failures == 0 ? "PASS: pencilkit_drawing" : "FAIL: \(failures) checks")
exit(failures == 0 ? 0 : 1)
