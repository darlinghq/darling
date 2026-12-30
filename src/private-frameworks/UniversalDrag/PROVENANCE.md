# UniversalDrag

A private framework: Apple documents nothing of it. The public types, enum cases, protocol requirements, default
extension methods, and signatures are derived solely from the Swift symbols that applications import. No Apple binary
was disassembled or listed, and no `.swiftinterface` or SDK header was read.

Darling has no Continuity drag transport: `DragController` tracks local surrogate/forwarding lifecycle state and
delivers cancellation notifications to the active handler or delegate.
