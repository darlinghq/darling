# FaceTimeMacHelperCore

A private framework: Apple documents nothing of it. The names and types are those of the Swift symbols that
applications import; names that no application imports are not here. No Apple binary was disassembled or listed, and
no `.swiftinterface` or SDK header was read.

Only the protocol that applications call through is here; nothing in Darling conforms to it.
MEASURED on macOS 26: `MemoryLayout<any MacHelper>.size` is 40, so MacHelper is not class-bound.
GUESS: SoundEventPlayerProtocol has no requirement that Darling needs.
