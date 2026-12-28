# VirtualGarage.framework provenance

There is no public documentation. The names come from the import records of Maps. Behavior was observed with `dlsym`, public
types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner). No headers, instruction listings, or method or
instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the classes | measured, [run 52039322238](https://github.com/cristim/darling/actions/runs/52039322238) and [run 52040297212](https://github.com/cristim/darling/actions/runs/52040297212) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Fields of the protocol buffer messages | unknown: a message with content cannot be read (nil), writing logs that the fields are missing |
| Contents and size of the settings (`...Config...`) | unknown, two empty pointers |
| Results of the functions for connector types | measured, [run 52039442210](https://github.com/cristim/darling/actions/runs/52039442210) |
| `IsEVRoutingSupported` | YES on macOS, [run 52039442210](https://github.com/cristim/darling/actions/runs/52039442210); NO here |
| `VGChargingNetworkStorageFromVGChargingNetwork` | an empty message for nil, measured, [run 52039442210](https://github.com/cristim/darling/actions/runs/52039442210); for a network it logs the call and returns nil |
| `startHosting...`, `stopHosting...` | they only log the call |
| The same calls to these functions, built on the Mac | gave the same results as macOS, except `IsEVRoutingSupported`, [run 52041009150](https://github.com/cristim/darling/actions/runs/52041009150) |
| Dylib versions `1.0.0`, 64-bit only | guess |
