// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Covers the QUIRK in src/frameworks/PaperKit/src/PaperViewController.swift: everything that exists gets a child that fills
// the view, a missing file gets none, and a second call adds a child. The expected values were measured on macOS 26.7.3.

import AppKit
import PaperKit

setvbuf(stdout, nil, _IONBF, 0)
var failures = 0
func check(_ condition: Bool, _ what: String) {
	print(condition ? "ok:" : "FAIL:", what)
	if !condition { failures += 1 }
}

func wait() { RunLoop.main.run(until: Date().addingTimeInterval(1)) }

_ = NSApplication.shared // PaperKit of macOS crashes without it when it shows a picture
let folder = FileManager.default.temporaryDirectory.appendingPathComponent("paperkit_view-\(getpid())")
try! FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
let picture = folder.appendingPathComponent("a.png"), text = folder.appendingPathComponent("a.txt"), document = folder.appendingPathComponent("a.pdf")
// A red PNG of 20 x 10.
try! Data(base64Encoded: "iVBORw0KGgoAAAANSUhEUgAAABQAAAAKCAIAAAA7N+mxAAAAFUlEQVR42mP4z8BANmIY1TyqmRACADFExzlExWpRAAAAAElFTkSuQmCC")!.write(to: picture)
try! Data("hello".utf8).write(to: text)
// A PDF with one red page of 20 x 10.
try! Data(base64Encoded: """
	JVBERi0xLjQKMSAwIG9iago8PC9UeXBlL0NhdGFsb2cvUGFnZXMgMiAwIFI+PgplbmRvYmoKMiAwIG9iago8PC9UeXBlL1BhZ2VzL0tpZHNbMyAwIFJd
	L0NvdW50IDE+PgplbmRvYmoKMyAwIG9iago8PC9UeXBlL1BhZ2UvUGFyZW50IDIgMCBSL01lZGlhQm94WzAgMCAyMCAxMF0vQ29udGVudHMgNCAwIFIv
	UmVzb3VyY2VzPDw+Pj4+CmVuZG9iago0IDAgb2JqCjw8L0xlbmd0aCAyND4+CnN0cmVhbQoxIDAgMCByZyAwIDAgMjAgMTAgcmUgZgplbmRzdHJlYW0K
	ZW5kb2JqCnhyZWYKMCA1CjAwMDAwMDAwMDAgNjU1MzUgZiAKMDAwMDAwMDAwOSAwMDAwMCBuIAowMDAwMDAwMDU0IDAwMDAwIG4gCjAwMDAwMDAxMDUg
	MDAwMDAgbiAKMDAwMDAwMDE5NyAwMDAwMCBuIAp0cmFpbGVyCjw8L1NpemUgNS9Sb290IDEgMCBSPj4Kc3RhcnR4cmVmCjI2OAolJUVPRgo=
	""", options: .ignoreUnknownCharacters)!.write(to: document)

let controller = PaperViewController(nibName: nil, bundle: nil)
check(controller.view.frame == NSRect(x: 0, y: 0, width: 100, height: 100) && controller.view.subviews.isEmpty, "an empty view of 100 x 100")
for (name, url, count) in [("missing file", folder.appendingPathComponent("none"), 0), ("picture", picture, 1), ("PDF", document, 1), ("text", text, 1), ("folder", folder, 1)] {
	for readOnly in [true, false] {
		let fresh = PaperViewController(nibName: nil, bundle: nil)
		fresh.view.setFrameSize(NSSize(width: 400, height: 300))
		fresh.display(url, readOnly: readOnly)
		wait()
		check(fresh.children.count == count && fresh.view.subviews.count == count, "\(name), readOnly \(readOnly): \(count) child")
		if count == 1 { check(fresh.view.subviews.first?.frame == fresh.view.bounds, "\(name): the child fills the view") }
	}
}
controller.display(picture, readOnly: true)
wait()
let first = controller.children.first
controller.display(text, readOnly: true)
wait()
check(controller.children.count == 2 && controller.children.first === first, "a second call adds a child")
controller.display(folder.appendingPathComponent("none"), readOnly: true)
wait()
check(controller.children.count == 2, "a missing file changes nothing")
try? FileManager.default.removeItem(at: folder)
print(failures == 0 ? "PASS: paperkit_view" : "FAIL: \(failures) checks")
exit(failures == 0 ? 0 : 1)
