# RealityFoundation.framework provenance

The symbol names and signatures come from the import records of applications that use RealityKit and RealityFoundation.
The meaning of the public RealityKit types (entities, transforms, bounding boxes, the perspective camera) follows Apple's
public RealityKit documentation. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names and signatures of the exported Swift symbols | from application import records |
| Initializers and members that are not among the imported symbols (`Scene.init(name:)`, `AnimationResource.init(name:duration:)`, `EnvironmentResource.init()`, event initializers and the like) | guess |
| `visualBounds` is empty: no component here has geometry | follows from the documented meaning of visual bounds |
| `preservingWorldTransform` keeps the world transform, shear included (the entity keeps the matrix) | from the documented purpose of the flag |
| The position, orientation and scale reported for a sheared entity | guess |
| `Entity(contentsOf:withName:)` always throws a `CocoaError`: no asset format can be decoded | guess |
| Animation controllers are invalid and stopped; `__Engine` never runs; subscriptions are never called | guess |
| Core handles identify their owner and nothing else; `Scene.fromCore` returns an empty scene | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
