# FaceTimeMacHelperCore

A private framework: Apple documents nothing of it. The names and types are those of the Swift symbols that
applications import; names that no application imports are not here. No Apple binary was disassembled or listed, and
no `.swiftinterface` or SDK header was read.

Only the protocol that applications call through is here; nothing in Darling conforms to it.
GUESS: MacHelper is class bound, and SoundEventPlayerProtocol has no requirement that Darling needs.
