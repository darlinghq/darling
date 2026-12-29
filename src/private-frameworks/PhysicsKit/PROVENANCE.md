# PhysicsKit.framework provenance

A placeholder with the names that Xcode imports from PhysicsKit. No physics is simulated.

| Fact | Source |
|---|---|
| Framework name, bundle version `A`, `current_version` 41.4.1 | the SDK's `PhysicsKit.tbd` |
| `compatibility_version` `1.0.0` | the SDK's `PhysicsKit.tbd` has none, which means `1.0.0` |
| The 22 class names and 11 symbol names | the imports of Xcode; also in the SDK's `PhysicsKit.tbd` |
| Parameter types of `PKPath::createPath`, `PKCAether::Evaluator` | the mangled names |
| Parameters of the C functions | NOT KNOWN; declared without any and ignored |
| That `fieldRepresentedObject` is a function, not a variable | GUESS |
| Result types of all functions | GUESS |
| `snoise2`, `srdnoise3` | names of publicly known simplex noise functions; they return 0 here, and `srdnoise3` writes no derivatives |
| `PKGet_PTM_RATIO` and `PKGet_INV_PTM_RATIO` return the float 1 | GUESS: not zero because callers may divide by them |
| `PKPath` and `PKCAether` are C++ classes | the SDK's `PhysicsKit.tbd` lists constructors for both |
| Superclass `NSObject` for every class | GUESS |
| An unknown initializer returns what `[super init]` returns | GUESS: classes of Xcode's SpriteKit inherit from these and need an object |
| Another method that is not known is logged and returns zero | Darling's `<darling-stub-forwarding.h>` |

No Apple library was inspected or run for this. The methods, protocols and superclasses of the classes are not known.

The SDK's `PhysicsKit.tbd` lists more names. They are not provided, because Xcode was not seen to require them.
