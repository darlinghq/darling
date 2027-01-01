// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Symbol effects of image views and bar button items. Nothing animates a symbol yet, so an effect that ends does so at
// once, and a transition replaces the image at once. An effect that runs until it is removed is remembered, because its
// completion is due only then. When completions are called, and with what, follows macOS 26.7.3 for a view in a window.
// There, a view without a window starts its effects when it is shown. Here they start at once.

import Dispatch
import Foundation
import Symbols

public typealias UISymbolEffectCompletion = (UISymbolEffectCompletionContext) -> Void

@MainActor
public struct UISymbolEffectCompletionContext {
    public let isFinished: Bool
    public private(set) weak var sender: AnyObject?
    public let effect: any SymbolEffect
}

// The effects on an image view, by type: those that run until they are removed, and those that leave the symbol changed.
private final class ActiveEffects {
    var running: [(type: ObjectIdentifier, effect: RunningEffect)] = []
    var held: Set<ObjectIdentifier> = []

    func end(_ type: ObjectIdentifier, _ isFinished: Bool) {
        if let i = running.firstIndex(where: { $0.type == type }) { running.remove(at: i).effect.end(isFinished) }
    }

    func endAll(_ isFinished: Bool) {
        let ended = running
        running = []
        held = []
        ended.forEach { $0.effect.end(isFinished) }
    }
}

// An effect starts after the caller has returned. Ending it before that counts as not finished.
private final class RunningEffect {
    private var isStarted = false
    private let completion: (Bool) -> Void

    init(_ completion: @escaping (Bool) -> Void) {
        self.completion = completion
        DispatchQueue.main.async { self.isStarted = true }
    }

    func end(_ isFinished: Bool) { completion(isStarted && isFinished) }
}

private var activeEffectsKey: UInt8 = 0

extension SymbolEffectOptions {
    // The options only tell whether they equal others.
    fileprivate func repeatsForever(byDefault: Bool) -> Bool {
        return self == repeating || self == `repeat`(.continuous) || byDefault && self == `repeat`(nil)
    }
}

extension UIImageView {
    public func addSymbolEffect(_ effect: some SymbolEffect & DiscreteSymbolEffect,
                                options: SymbolEffectOptions = .default, animated: Bool = true,
                                completion: UISymbolEffectCompletion? = nil) {
        add(effect, options, held: false, completion)
    }

    public func addSymbolEffect(_ effect: some SymbolEffect & IndefiniteSymbolEffect,
                                options: SymbolEffectOptions = .default, animated: Bool = true,
                                completion: UISymbolEffectCompletion? = nil) {
        add(effect, options, held: true, completion)
    }

    public func addSymbolEffect(_ effect: some SymbolEffect & DiscreteSymbolEffect & IndefiniteSymbolEffect,
                                options: SymbolEffectOptions = .default, animated: Bool = true,
                                completion: UISymbolEffectCompletion? = nil) {
        add(effect, options, held: false, completion)
    }

    public func removeSymbolEffect(ofType effect: some SymbolEffect & DiscreteSymbolEffect,
                                   options: SymbolEffectOptions = .default, animated: Bool = true,
                                   completion: UISymbolEffectCompletion? = nil) {
        remove(effect, animated, completion)
    }

    public func removeSymbolEffect(ofType effect: some SymbolEffect & IndefiniteSymbolEffect,
                                   options: SymbolEffectOptions = .default, animated: Bool = true,
                                   completion: UISymbolEffectCompletion? = nil) {
        remove(effect, animated, completion)
    }

    public func removeSymbolEffect(ofType effect: some SymbolEffect & DiscreteSymbolEffect & IndefiniteSymbolEffect,
                                   options: SymbolEffectOptions = .default, animated: Bool = true,
                                   completion: UISymbolEffectCompletion? = nil) {
        remove(effect, animated, completion)
    }

    public func removeAllSymbolEffects(options: SymbolEffectOptions = .default, animated: Bool = true) {
        activeEffects.endAll(animated)
    }

    // As on macOS, the completion is told that nothing ended when either image is not a symbol.
    public func setSymbolImage(_ image: UIImage, contentTransition: some SymbolEffect & ContentTransitionSymbolEffect,
                               options: SymbolEffectOptions = .default, completion: UISymbolEffectCompletion? = nil) {
        let symbols = self.image?.isSymbolImage == true && image.isSymbolImage
        self.image = image
        report(contentTransition, symbols, completion)
    }

    // The image is no longer a symbol.
    @objc func _darlingEndSymbolEffects() {
        _associated(&activeEffectsKey, ActiveEffects.self)?.endAll(false)
    }

    private var activeEffects: ActiveEffects {
        if let active = _associated(&activeEffectsKey, ActiveEffects.self) { return active }
        let active = ActiveEffects()
        _associate(&activeEffectsKey, active)
        return active
    }

    // Always after the caller has returned.
    private func report(_ effect: any SymbolEffect, _ isFinished: Bool, _ completion: UISymbolEffectCompletion?) {
        guard let completion else { return }
        DispatchQueue.main.async { [weak self] in
            completion(UISymbolEffectCompletionContext(isFinished: isFinished, sender: self, effect: effect))
        }
    }

    // held: the effect leaves the symbol changed until it is removed, such as a scale.
    private func add<T: SymbolEffect>(_ effect: T, _ options: SymbolEffectOptions, held: Bool,
                                      _ completion: UISymbolEffectCompletion?) {
        guard image?.isSymbolImage == true else { return report(effect, false, completion) }
        let active = activeEffects, type = ObjectIdentifier(T.self)
        active.end(type, true)
        if effect is AppearSymbolEffect || effect is DrawOnSymbolEffect {
            // Only a symbol that is hidden can appear.
            let hiding: any SymbolEffect.Type = effect is AppearSymbolEffect
                ? DisappearSymbolEffect.self : DrawOffSymbolEffect.self
            active.held.insert(type)
            return report(effect, active.held.remove(ObjectIdentifier(hiding)) != nil, completion)
        }
        if held {
            active.held.insert(type)
        } else if options.repeatsForever(byDefault: effect is PulseSymbolEffect || effect is VariableColorSymbolEffect) {
            active.running.append((type, RunningEffect { [weak self] in self?.report(effect, $0, completion) }))
            return
        }
        report(effect, true, completion)
    }

    // Removing an effect ends it, but only the removal of a held one counts as finished itself.
    private func remove<T: SymbolEffect>(_ effect: T, _ animated: Bool, _ completion: UISymbolEffectCompletion?) {
        let active = activeEffects, type = ObjectIdentifier(T.self)
        report(effect, active.held.remove(type) != nil, completion)
        active.end(type, animated)
    }
}

extension UIBarButtonItem {
    public func addSymbolEffect(_ effect: some SymbolEffect & DiscreteSymbolEffect,
                                options: SymbolEffectOptions = .default, animated: Bool = true) {}

    public func addSymbolEffect(_ effect: some SymbolEffect & IndefiniteSymbolEffect,
                                options: SymbolEffectOptions = .default, animated: Bool = true) {}

    public func addSymbolEffect(_ effect: some SymbolEffect & DiscreteSymbolEffect & IndefiniteSymbolEffect,
                                options: SymbolEffectOptions = .default, animated: Bool = true) {}

    public func removeSymbolEffect(ofType effect: some SymbolEffect & DiscreteSymbolEffect,
                                   options: SymbolEffectOptions = .default, animated: Bool = true) {}

    public func removeSymbolEffect(ofType effect: some SymbolEffect & IndefiniteSymbolEffect,
                                   options: SymbolEffectOptions = .default, animated: Bool = true) {}

    public func removeSymbolEffect(ofType effect: some SymbolEffect & DiscreteSymbolEffect & IndefiniteSymbolEffect,
                                   options: SymbolEffectOptions = .default, animated: Bool = true) {}

    public func removeAllSymbolEffects(options: SymbolEffectOptions = .default, animated: Bool = true) {}
}

extension UISymbolContentTransition {
    public convenience init(_ transition: any ContentTransitionSymbolEffect & SymbolEffect,
                            options: SymbolEffectOptions = .default) {
        self.init(contentTransition: transition, options: options)
    }
}
