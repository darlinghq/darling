# VFX.framework provenance

There is no public documentation. The install path and type, property, and class dispatch signatures come from the load commands and import records of Mac Catalyst applications that link `/System/iOSSupport/System/Library/PrivateFrameworks/VFX.framework`. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Mac Catalyst install path (`/System/iOSSupport/System/Library/PrivateFrameworks/VFX.framework`) | observed from application load commands |
| Swift class & property signatures (`VFXScene.effects: [VFXEffect]`, `VFXEffect.scene: VFXScene?`, `VFXEffect` metadata accessor) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from dispatch thunk (`Tj`) symbols |
| Pure Swift class hierarchy (not `NSObject` subclass), `open` subclassability, `init()`/`init(effects:)`, weak back-reference `VFXEffect.scene`, and `addEffect`/`removeEffect`/`removeAllEffects` ownership management | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
