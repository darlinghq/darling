# MapsSupport.framework provenance

There is no public documentation. The names come from the import records of Maps. Behavior was observed with `dlsym`, public
types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner). No headers, instruction listings, or method or
instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the classes | measured, [run 52039322238](https://github.com/cristim/darling/actions/runs/52039322238) and [run 52040297212](https://github.com/cristim/darling/actions/runs/52040297212) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Fields of the protocol buffer messages | unknown: a message with content cannot be read (nil), writing logs that the fields are missing |
| Text of the strings | measured, [run 52039322238](https://github.com/cristim/darling/actions/runs/52039322238) |
| Contents and size of the settings (`...Config...`) | unknown, two empty pointers |
| Transport types 1, 2 and 5 are supported | measured for -1 to 8, [run 52039442210](https://github.com/cristim/darling/actions/runs/52039442210); that the two functions take such a number is inferred from their names |
| Sharing a trip is not available | macOS gave NO on a runner without an account, [run 52039442210](https://github.com/cristim/darling/actions/runs/52039442210); there it depends on the account, here it is always NO |
| `MSPSharedTripServiceNameForRawServiceName` | gave nil for all 11 names that were tried, [run 52039442210](https://github.com/cristim/darling/actions/runs/52039442210); which names it knows is unknown. It logs the call and returns nil |
| `MSPHistoryEntry...` and `MSPUGC...` functions | unknown, they log the call and return nil; completion blocks are not called |
| The same calls to these functions, built on the Mac | gave the same results as macOS, except `MSPBundle`, which was not in a framework there, [run 52041009150](https://github.com/cristim/darling/actions/runs/52041009150) |
| Dylib versions `1.0.0`, 64-bit only | guess |
