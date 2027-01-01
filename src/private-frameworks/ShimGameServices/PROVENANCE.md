# ShimGameServices

A private framework: Apple documents nothing of it. The public type, conformance, and initializer are those of the
Swift symbols that applications import; `localPlayer` is exposed as a read-only property for the stored player
reference. No Apple binary was disassembled or listed, and no `.swiftinterface` or SDK header was read.

Darling has no game services backend: `ShimGameServicesRoot` stores the supplied player reference and conforms to
`GameServiceRootProtocol`.
