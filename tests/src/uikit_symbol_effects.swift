// Copyright (C) 2026 Lubos Dolezel
//
// When image views call the completions of symbol effects, and with what. The expectations hold on macOS 26.7.3 (Mac
// Catalyst). There, a view without a window starts most effects only when it is shown, so the tests of those run on
// Darling only, with what macOS does in a window. Needs a display.

import Foundation
import Symbols
import UIKit

var failures = 0
var got: [String] = [] // The last calls, for a failure.

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what), last calls \(got)")
        failures += 1
    }
}

MainActor.assumeIsolated {
    let symbol = UIImage(systemName: "star")!, picture = UIGraphicsImageRenderer(size: CGSize(width: 4, height: 4)).image { _ in }
    check(symbol.isSymbolImage && !picture.isSymbolImage, "images")

    // Until what the main queue holds has run, and what that added. macOS also needs time to show the effects.
    let isDarling = UIImageView.instancesRespond(to: NSSelectorFromString("_darlingEndSymbolEffects"))
    func later() {
        guard isDarling else { return RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.5)) }
        let start = Date()
        for _ in 0..<2 {
            var isDone = false
            DispatchQueue.main.async { isDone = true }
            while !isDone && Date().timeIntervalSince(start) < 10 {
                RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.02))
            }
            check(isDone, "main queue")
        }
        let time = Date().timeIntervalSince(start)
        if time > 0.2 { print("the main queue took \(time) s") }
    }

    // Runs the effects on a new view, and returns the calls as "name finished effect".
    func calls(_ image: UIImage?, _ body: (UIImageView, @escaping (String) -> UISymbolEffectCompletion) -> Void) -> [String] {
        let view = UIImageView(image: image)
        var seen: [String] = []
        got = []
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
        got = seen
        check(seen.isEmpty, "called before the caller returned")
        later()
        got = seen.sorted()
        return got
    }

    for image in [picture, nil] {
        check(calls(image) { $0.addSymbolEffect(.bounce, completion: $1("bounce")) }
            == ["bounce false BounceSymbolEffect"], "no symbol")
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

    guard isDarling else { return }
    check(calls(symbol) { $0.addSymbolEffect(.bounce, completion: $1("bounce")) } == ["bounce true BounceSymbolEffect"], "bounce")
    check(calls(symbol) { $0.addSymbolEffect(.appear, completion: $1("appear")) }
        == ["appear false AppearSymbolEffect"], "visible")
    check(calls(symbol) {
        $0.addSymbolEffect(.disappear)
        $0.addSymbolEffect(.appear, completion: $1("appear"))
    } == ["appear true AppearSymbolEffect"], "hidden, then shown")
    // The effects of a view that ran for a while.
    func running(_ end: (UIImageView) -> Void) -> [String] {
        let view = UIImageView(image: symbol)
        var seen: [String] = []
        got = []
        for name in ["first", "second"] {
            let completion: UISymbolEffectCompletion = { context in
                MainActor.assumeIsolated { seen.append("\(name) \(context.isFinished)") }
            }
            if name == "first" { view.addSymbolEffect(.pulse, completion: completion) }
            else { view.addSymbolEffect(.bounce, options: .repeating, completion: completion) }
        }
        later()
        got = seen
        check(seen.isEmpty, "still running")
        end(view)
        later()
        got = seen
        return got
    }
    check(running { $0.removeSymbolEffect(ofType: .pulse) } == ["first true"], "removed later")
    check(running { $0.removeSymbolEffect(ofType: .pulse, animated: false) } == ["first false"], "removed later, not animated")
    check(running { $0.removeAllSymbolEffects() } == ["first true", "second true"], "all removed later")
    check(running { $0.addSymbolEffect(.pulse) } == ["first true"], "replaced later")
    check(running { $0.image = picture } == ["first false", "second false"], "no symbol any more")
    check(running { $0.setSymbolImage(symbol, contentTransition: .replace) } == [], "another symbol")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
