// Copyright (C) 2026 Lubos Dolezel
//
// When image views call the completions of symbol effects, and with what. The expectations hold on macOS 26.7.3 (Mac
// Catalyst) for a view without a window. Needs a display.

import Foundation
import Symbols
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

MainActor.assumeIsolated {
    let symbol = UIImage(systemName: "star")!, picture = UIGraphicsImageRenderer(size: CGSize(width: 4, height: 4)).image { _ in }
    check(symbol.isSymbolImage && !picture.isSymbolImage, "images")

    // Runs the effects on a new view, and returns the calls as "name finished effect".
    func calls(_ image: UIImage?, _ body: (UIImageView, @escaping (String) -> UISymbolEffectCompletion) -> Void) -> [String] {
        let view = UIImageView(image: image)
        var seen: [String] = []
        body(view) { name in
            { context in
                check(Thread.isMainThread, "\(name): thread")
                MainActor.assumeIsolated {
                    let isSender = context.sender === view, isFinished = context.isFinished, effect = context.effect
                    check(isSender, "\(name): sender")
                    seen.append("\(name) \(isFinished) \(type(of: effect))")
                }
            }
        }
        check(seen.isEmpty, "called before the caller returned")
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.5))
        return seen.sorted()
    }

    for image in [picture, nil] {
        check(calls(image) { $0.addSymbolEffect(.bounce, completion: $1("bounce")) } == ["bounce false BounceSymbolEffect"], "no symbol")
    }
    check(calls(symbol) { $0.addSymbolEffect(.disappear, animated: false, completion: $1("disappear")) }
        == ["disappear true DisappearSymbolEffect"], "disappear")
    check(calls(symbol) { $0.removeSymbolEffect(ofType: .scale, completion: $1("remove")) }
        == ["remove false ScaleSymbolEffect"], "nothing to remove")
    check(calls(symbol) { $0.addSymbolEffect(.pulse, completion: $1("pulse")) } == [], "a pulse runs until it is removed")
    check(calls(symbol) {
        $0.addSymbolEffect(.pulse, completion: $1("pulse"))
        $0.removeSymbolEffect(ofType: .pulse, completion: $1("remove"))
    } == ["pulse false PulseSymbolEffect", "remove false PulseSymbolEffect"], "removed at once")
    check(calls(symbol) {
        $0.addSymbolEffect(.pulse, completion: $1("first"))
        $0.addSymbolEffect(.pulse, completion: $1("second"))
    } == ["first false PulseSymbolEffect"], "replaced at once")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
