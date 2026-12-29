# ToolKit.framework provenance

There is no public documentation. The six Swift symbol names come from the import records of applications that link `ToolKit.framework`:

| Fact | Status |
|---|---|
| `ContainerDefinition` struct name, `containerId` and `name` `String` getters, `==`, and `Hashable` conformance | from the imported Swift symbol names |
| Value storage, memberwise `init(containerId:name:)`, and `Sendable` conformance | clean-room Swift value type semantics; `init` is not imported directly |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
