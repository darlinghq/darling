# AppIntentsServices

A private framework: Apple documents nothing of it. The public protocols, inheritance hierarchy, value types,
`CustomAppEntityRepresentationBase` class, and default extension members are derived solely from the Swift symbols
that applications import. No Apple binary was disassembled or listed, and no `.swiftinterface` or SDK header was read.

Darling has no App Intents execution daemon: the protocol defaults and base class return conservative empty/nil/false
values without IPC.
